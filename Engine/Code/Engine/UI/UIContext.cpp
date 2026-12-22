// Bradley Christensen - 2022-2026
#include "UIContext.h"
#include "UILayout.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Core/EngineCommon.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Window/Window.h"
#include <algorithm>



static constexpr float MIN_UI_WIDTH = 1440.f;
static constexpr float MIN_UI_HEIGHT = 1080.f;



//----------------------------------------------------------------------------------------------------------------------
void UIContext::BeginFrame(InputSystem const& input, Window const& window, Font const* font)
{
	m_input = &input;
	m_font = font;
	m_drawList.Clear();
	m_solidBounds.clear();
	m_isInteractive = true;
	m_nextPressedID = UIID();

#if defined(_DEBUG)
	m_frameIDs.clear();
#endif

	Vec2 const resolution = Vec2(window.GetRenderResolution());
	if (resolution.x > 0.f && resolution.y > 0.f) // Keep the last one while the window has no size
	{
		float const pixelsPerUnit = MathUtils::Min(resolution.x / MIN_UI_WIDTH, resolution.y / MIN_UI_HEIGHT);
		m_dims = Vec2(resolution.x / pixelsPerUnit, resolution.y / pixelsPerUnit);
	}
	m_camera.SetOrthoBounds2D(GetBounds());

	// Losing focus releases the mouse buttons (see InputSystem::HandleFocusChanged), which shouldn't click anything
	m_hasFocus = window.HasFocus();
	if (!m_hasFocus)
	{
		m_pressedID = UIID();
	}

	m_mousePosition = GetUIPosition(input.GetMouseClientRelativePosition());
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::EndFrame()
{
	m_pressedID = m_nextPressedID;
	m_input = nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::Render(Renderer& renderer) const
{
	renderer.BeginCamera(&m_camera);
	m_drawList.Render(renderer, m_font);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::ReleaseResources(Renderer& renderer)
{
	m_drawList.ReleaseResources(renderer);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::Panel(AABB2 const& bounds)
{
	Panel(bounds, m_style.m_panelTint);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::Panel(AABB2 const& bounds, Rgba8 const& tint)
{
	m_drawList.AddQuad(bounds, tint);
	m_solidBounds.push_back(bounds);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::BackgroundPanel(AABB2 const& bounds)
{
	m_drawList.AddQuad(bounds, m_style.m_panelTint);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::Label(AABB2 const& bounds, std::string const& text, Vec2 const& alignment /*= Vec2(0.f, 0.f)*/)
{
	Label(bounds, text, alignment, m_style.m_textSize, m_style.m_textTint);
}



//----------------------------------------------------------------------------------------------------------------------
// Positions each line itself instead of using Font::AddVertsForAlignedText2D, which aligns text relative to a point: there,
// text to the right of the point also has its lines aligned to the right.
//
void UIContext::Label(AABB2 const& bounds, std::string const& text, Vec2 const& alignment, float textSize, Rgba8 const& tint)
{
	if (!m_font || text.empty())
	{
		return;
	}

	std::vector<std::string> const lines = StringUtils::SplitStringOnDelimiter(text, '\n');
	float const lineAdvance = textSize * (1.f + m_style.m_lineSpacing);
	float const textHeight = textSize + lineAdvance * (static_cast<float>(lines.size()) - 1.f);
	float const textTop = MathUtils::RangeMap(alignment.y, -1.f, 1.f, bounds.mins.y + textHeight, bounds.maxs.y);

	for (size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex)
	{
		std::string const& line = lines[lineIndex];
		Vec2 lineMins;
		lineMins.x = MathUtils::RangeMap(alignment.x, -1.f, 1.f, bounds.mins.x, bounds.maxs.x - m_font->GetLineWidth(textSize, line));
		lineMins.y = textTop - textSize - lineAdvance * static_cast<float>(lineIndex);
		m_drawList.AddTextLine(lineMins, textSize, line, tint);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::FittedLabel(AABB2 const& bounds, std::string const& text)
{
	FittedLabel(bounds, text, Font::AlignCentered, m_style.m_textPadding, m_style.m_textTint);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::Image(AABB2 const& bounds, GridSpriteSheet const& spriteSheet, int spriteIndex, Rgba8 const& tint)
{
	float const aspect = spriteSheet.GetSpriteAspect();
	float const height = MathUtils::Min(bounds.GetHeight(), bounds.GetWidth() / aspect);
	AABB2 const imageBounds = UILayout::Anchor(bounds, Vec2(height * aspect, height), Font::AlignCentered);
	m_drawList.AddSprite(imageBounds, spriteSheet, spriteIndex, tint);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::ProgressBar(AABB2 const& bounds, float fraction, std::string const& text)
{
	ProgressBar(bounds, fraction, text, m_style.m_sliderFillTint);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::ProgressBar(AABB2 const& bounds, float fraction, std::string const& text, Rgba8 const& fillTint)
{
	AABB2 fillBounds = bounds;
	fillBounds.maxs.x = bounds.mins.x + bounds.GetWidth() * MathUtils::Clamp(fraction, 0.f, 1.f);

	// Not solid: it can't be clicked, so it shouldn't take the mouse from what's under a see-through panel
	m_drawList.AddQuad(bounds, m_style.m_sliderTrackTint);
	m_drawList.AddQuad(fillBounds, fillTint);
	FittedLabel(bounds, text, Font::AlignCentered, m_style.m_textPadding, m_style.m_textTint);
}



//----------------------------------------------------------------------------------------------------------------------
bool UIContext::Button(UIID const& id, AABB2 const& bounds, std::string const& text, UIButtonParams const& params /*= UIButtonParams()*/)
{
	return AddButton(id, bounds, text, params.m_isSelected ? m_style.m_toggleOnTint : m_style.m_buttonTint, params) > 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool UIContext::Toggle(UIID const& id, AABB2 const& bounds, bool& value)
{
	int const numClicks = AddButton(id, bounds, value ? "On" : "Off", value ? m_style.m_toggleOnTint : m_style.m_buttonTint, UIButtonParams());
	if (numClicks % 2 == 0)
	{
		return false;
	}

	value = !value;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool UIContext::Slider(UIID const& id, AABB2 const& bounds, float& value, float minValue, float maxValue)
{
	CheckIDIsUnique(id, "slider");

	// The middle of the handle goes from one end of this to the other
	float const halfHandleWidth = m_style.m_sliderHandleWidth * 0.5f;
	float const trackMinX = bounds.mins.x + halfHandleWidth;
	float const trackMaxX = bounds.maxs.x - halfHandleWidth;

	float const previousValue = value;
	float mouseX = 0.f;
	if (CanInteract() && UpdateSlider(id, bounds, mouseX))
	{
		value = MathUtils::RangeMapClamped(mouseX, trackMinX, trackMaxX, minValue, maxValue);
	}

	bool const isHovered = CanInteract() && (bounds.IsPointInside(m_mousePosition) || m_nextPressedID == id);
	float const handleX = MathUtils::RangeMapClamped(value, minValue, maxValue, trackMinX, trackMaxX);

	AABB2 fillBounds = bounds;
	fillBounds.maxs.x = handleX;
	AABB2 handleBounds = bounds;
	handleBounds.mins.x = handleX - halfHandleWidth;
	handleBounds.maxs.x = handleX + halfHandleWidth;

	Rgba8 const borderTint = isHovered ? m_style.m_borderHoveredTint : m_style.m_borderTint;
	Panel(bounds, m_style.m_sliderTrackTint);
	m_drawList.AddQuad(fillBounds, m_style.m_sliderFillTint);
	m_drawList.AddBorder(bounds, m_style.m_borderThickness, borderTint);
	m_drawList.AddQuad(handleBounds, isHovered ? m_style.m_buttonHoveredTint : m_style.m_buttonTint);
	m_drawList.AddBorder(handleBounds, m_style.m_borderThickness, borderTint);

	return value != previousValue;
}



//----------------------------------------------------------------------------------------------------------------------
// Goes around to the other end after the first and last options
//
bool UIContext::Selector(UIID const& id, AABB2 const& bounds, std::vector<std::string> const& options, int& selectedIndex)
{
	int const numOptions = static_cast<int>(options.size());
	if (numOptions == 0)
	{
		return false;
	}

	AABB2 textBounds = bounds;
	AABB2 const previousBounds = UILayout::CutLeft(textBounds, bounds.GetHeight());
	AABB2 const nextBounds = UILayout::CutRight(textBounds, bounds.GetHeight());

	int const previousIndex = selectedIndex;
	int const step = AddButton(id.GetChild(1), nextBounds, ">", m_style.m_buttonTint, UIButtonParams())
		- AddButton(id.GetChild(0), previousBounds, "<", m_style.m_buttonTint, UIButtonParams());

	selectedIndex = (MathUtils::Clamp(selectedIndex, 0, numOptions - 1) + step) % numOptions;
	if (selectedIndex < 0)
	{
		selectedIndex += numOptions;
	}

	Panel(textBounds, m_style.m_sliderTrackTint);
	FittedLabel(textBounds, options[selectedIndex], Font::AlignCentered, m_style.m_textPadding, m_style.m_textTint);

	return selectedIndex != previousIndex;
}



//----------------------------------------------------------------------------------------------------------------------
// To the right of the bounds, or the left if it doesn't fit. Isn't counted by IsPointOverUI, the mouse is never on it.
//
void UIContext::Tooltip(AABB2 const& bounds, std::string const& text)
{
	constexpr float gap = 10.f;

	if (!m_font || !CanInteract() || !bounds.IsPointInside(m_mousePosition))
	{
		return;
	}

	float const padding = m_style.m_textPadding;
	std::string const wrappedText = m_font->WrapText(m_style.m_textSize, m_style.m_tooltipWidth - padding * 2.f, text);
	Vec2 const dims = m_font->GetTextDims(m_style.m_textSize, m_style.m_lineSpacing, wrappedText) + Vec2(padding, padding) * 2.f;

	float minX = bounds.maxs.x + gap;
	if (minX + dims.x > m_dims.x)
	{
		minX = bounds.mins.x - gap - dims.x;
	}
	AABB2 tooltipBounds = AABB2(minX, bounds.maxs.y - dims.y, minX + dims.x, bounds.maxs.y);
	tooltipBounds.ClampInside(GetBounds());

	m_drawList.AddQuad(tooltipBounds, m_style.m_tooltipTint);
	m_drawList.AddBorder(tooltipBounds, m_style.m_borderThickness, m_style.m_borderTint);
	tooltipBounds.Squeeze(padding);
	Label(tooltipBounds, wrappedText, Font::AlignTopLeft);
}



//----------------------------------------------------------------------------------------------------------------------
void UIContext::SetIsInteractive(bool isInteractive)
{
	m_isInteractive = isInteractive;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 UIContext::GetBounds() const
{
	return AABB2(Vec2(0.f, 0.f), m_dims);
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 UIContext::GetMousePosition() const
{
	return m_mousePosition;
}



//----------------------------------------------------------------------------------------------------------------------
UIDrawList const& UIContext::GetDrawList() const
{
	return m_drawList;
}



//----------------------------------------------------------------------------------------------------------------------
bool UIContext::IsPointOverUI(Vec2 const& mouseClientRelativePosition) const
{
	Vec2 const position = GetUIPosition(mouseClientRelativePosition);
	for (AABB2 const& bounds : m_solidBounds)
	{
		if (bounds.IsPointInside(position))
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
// Debug only. Two buttons with the same ID would both think they were pressed, see UIID.
//
void UIContext::CheckIDIsUnique(UIID const& id, std::string const& text)
{
#if defined(_DEBUG)
	ASSERT_OR_DIE(id.IsValid(), StringUtils::StringF("UIContext: the button \"%s\" has no ID", text.c_str()));

	bool const isUnique = std::find(m_frameIDs.begin(), m_frameIDs.end(), id) == m_frameIDs.end();
	ASSERT_OR_DIE(isUnique, StringUtils::StringF("UIContext: the button \"%s\" has the same ID as another one this frame", text.c_str()));

	m_frameIDs.push_back(id);
#else
	UNUSED(id)
	UNUSED(text)
#endif
}



//----------------------------------------------------------------------------------------------------------------------
int UIContext::GetKeyJustPressed() const
{
	if (!CanInteract())
	{
		return 0;
	}

	for (InputEvent const& event : m_input->GetFrameEvents())
	{
		int const key = event.GetKeyJustPressed();
		if (key != 0)
		{
			return key;
		}
	}
	return 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool UIContext::CanInteract() const
{
	return m_isInteractive && m_hasFocus;
}



//----------------------------------------------------------------------------------------------------------------------
// Returns how many times it was clicked
//
int UIContext::AddButton(UIID const& id, AABB2 const& bounds, std::string const& text, Rgba8 const& normalTint, UIButtonParams const& params)
{
	CheckIDIsUnique(id, text);

	bool const canClick = params.m_isEnabled && CanInteract();
	int const numClicks = canClick ? CountClicks(id, bounds, params) : 0;
	bool const isHovered = canClick && bounds.IsPointInside(m_mousePosition);
	bool const isPressed = isHovered && m_nextPressedID == id;

	Rgba8 tint = normalTint;
	if (!params.m_isEnabled)
	{
		// Still shows which one is selected, e.g. a setting that can only be changed somewhere else
		tint = params.m_isSelected ? m_style.m_toggleOnDisabledTint : m_style.m_buttonDisabledTint;
	}
	else if (isPressed)
	{
		tint = m_style.m_buttonPressedTint;
	}
	else if (isHovered && !params.m_isSelected) // The border still shows it's hovered
	{
		tint = m_style.m_buttonHoveredTint;
	}

	if (params.m_image)
	{
		// Selected image buttons look hovered, since there's no border to show it
		Rgba8 imageTint = m_style.m_imageButtonTint;
		if (!params.m_isEnabled)
		{
			imageTint = m_style.m_imageButtonDisabledTint;
		}
		else if (isPressed)
		{
			imageTint = m_style.m_imageButtonPressedTint;
		}
		else if (isHovered || params.m_isSelected)
		{
			imageTint = m_style.m_imageButtonHoveredTint;
		}
		m_drawList.AddSprite(bounds, *params.m_image, 0, imageTint);
	}
	else
	{
		m_drawList.AddQuad(bounds, tint);
		m_drawList.AddBorder(bounds, m_style.m_borderThickness, isHovered ? m_style.m_borderHoveredTint : m_style.m_borderTint);
	}
	if (params.m_isSolid)
	{
		m_solidBounds.push_back(bounds);
	}
	float const textPadding = params.m_textPadding > 0.f ? params.m_textPadding : m_style.m_textPadding;
	bool const isTextBright = params.m_isEnabled || params.m_isSelected;
	FittedLabel(bounds, text, params.m_textAlignment, textPadding, isTextBright ? m_style.m_textTint : m_style.m_disabledTextTint);

	return numClicks;
}



//----------------------------------------------------------------------------------------------------------------------
// A click is the mouse going down and coming back up on it. Goes through the events in order, so a click isn't missed if
// it both starts and ends during a slow frame.
//
int UIContext::CountClicks(UIID const& id, AABB2 const& bounds, UIButtonParams const& params)
{
	int numClicks = 0;
	bool isPressed = m_pressedID == id;

	for (InputEvent const& event : m_input->GetFrameEvents())
	{
		bool const isInside = bounds.IsPointInside(GetUIPosition(event.GetMouseClientRelativePosition()));
		if (event.WasMouseButtonJustPressed(0))
		{
			isPressed = isInside;
			if (isInside && params.m_isClickedOnPress)
			{
				++numClicks;
			}
		}
		else if (event.WasMouseButtonJustReleased(0))
		{
			if (isPressed && isInside && !params.m_isClickedOnPress)
			{
				++numClicks;
			}
			isPressed = false;
		}
		else if (params.m_hotkey != 0 && event.WasKeyJustPressed(params.m_hotkey))
		{
			++numClicks;
		}
	}

	if (isPressed)
	{
		m_nextPressedID = id;
	}
	return numClicks;
}



//----------------------------------------------------------------------------------------------------------------------
// Returns true if it was dragged this frame, and where to. Once the mouse goes down on it, it follows the mouse anywhere
// until it comes up.
//
bool UIContext::UpdateSlider(UIID const& id, AABB2 const& bounds, float& out_mouseX)
{
	bool wasDragged = false;
	bool isPressed = m_pressedID == id;

	for (InputEvent const& event : m_input->GetFrameEvents())
	{
		Vec2 const position = GetUIPosition(event.GetMouseClientRelativePosition());
		if (event.WasMouseButtonJustPressed(0))
		{
			isPressed = bounds.IsPointInside(position);
		}
		else if (event.WasMouseButtonJustReleased(0) && isPressed)
		{
			out_mouseX = position.x;
			wasDragged = true;
			isPressed = false;
		}
	}

	if (isPressed)
	{
		m_nextPressedID = id;
		out_mouseX = m_mousePosition.x;
		wasDragged = true;
	}
	return wasDragged;
}



//----------------------------------------------------------------------------------------------------------------------
// Centered, and smaller if it doesn't fit
//
void UIContext::FittedLabel(AABB2 const& bounds, std::string const& text, Vec2 const& alignment, float padding, Rgba8 const& tint)
{
	AABB2 textBounds = bounds;
	textBounds.mins.x += padding;
	textBounds.maxs.x = MathUtils::Max(textBounds.mins.x, bounds.maxs.x - padding);

	float textSize = m_style.m_textSize;
	if (m_font)
	{
		float const textWidth = m_font->GetTextWidth(textSize, text);
		float const maxTextWidth = textBounds.GetWidth();
		if (textWidth > maxTextWidth)
		{
			textSize *= maxTextWidth / textWidth;
		}
	}
	Label(textBounds, text, alignment, textSize, tint);
}



//----------------------------------------------------------------------------------------------------------------------
float UIContext::GetTextWidth(std::string const& text) const
{
	if (!m_font)
	{
		return 0.f;
	}
	return m_font->GetTextWidth(m_style.m_textSize, text);
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 UIContext::GetUIPosition(Vec2 const& mouseClientRelativePosition) const
{
	return Vec2(mouseClientRelativePosition.x * m_dims.x, mouseClientRelativePosition.y * m_dims.y);
}
