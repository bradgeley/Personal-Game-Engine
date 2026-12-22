// Bradley Christensen - 2022-2026
#pragma once
#include "UIDrawList.h"
#include "UIID.h"
#include "UIStyle.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Camera.h"
#include <string>
#include <vector>



class Font;
class GridSpriteSheet;
class InputSystem;
class Renderer;
class Window;



//----------------------------------------------------------------------------------------------------------------------
struct UIButtonParams
{
	int m_hotkey = 0; // Key code that does the same as clicking it. 0 means none
	bool m_isClickedOnPress = false; // Clicks as soon as the mouse goes down on it, instead of when it comes back up
	bool m_isEnabled = true;
	bool m_isSelected = false; // Highlighted
	bool m_isSolid = true; // False lets the mouse through, e.g. a disabled button on a see-through panel
	Vec2 m_textAlignment = Vec2(0.f, 0.f); // See Font::AlignLeftCenter etc
	float m_textPadding = 0.f; // Between the text and the sides. 0 means the same as UIStyle::m_textPadding
	GridSpriteSheet const* m_image = nullptr; // Sprite 0 is stretched over the button instead of the panel and border. Has to stay loaded until it's drawn
};



//----------------------------------------------------------------------------------------------------------------------
// UI Context
//
// An immediate mode UI: there are no button objects to make or keep track of. Every frame, call BeginFrame, then a function
// for each thing that should be on screen, then EndFrame. Whatever is added later is drawn on top.
//
//		AABB2 column = UILayout::Anchor(ui.GetBounds(), Vec2(400.f, 500.f), Font::AlignCentered);
//		if (ui.Button("Quit", UILayout::CutTop(column, 70.f), "Quit"))
//		{
//			// Clicked this frame
//		}
//
// Positions and sizes are in UI units, not pixels. The screen is always at least 1440 x 1080 units, and bigger in one
// direction to match the window's shape, so a layout looks the same at any resolution.
//
// Buttons shouldn't overlap, a click on both would click both. To put a popup over other UI, add the other UI with
// SetIsInteractive(false) first.
//
class UIContext
{
public:

	void BeginFrame(InputSystem const& input, Window const& window, Font const* font);
	void EndFrame();
	void Render(Renderer& renderer) const; // Begin the window first
	void ReleaseResources(Renderer& renderer);

	// Widgets
	void Panel(AABB2 const& bounds);
	void Panel(AABB2 const& bounds, Rgba8 const& tint);
	void BackgroundPanel(AABB2 const& bounds); // The mouse goes through it, so it doesn't count for IsPointOverUI
	void Label(AABB2 const& bounds, std::string const& text, Vec2 const& alignment = Vec2(0.f, 0.f)); // See Font::AlignTopLeft etc
	void Label(AABB2 const& bounds, std::string const& text, Vec2 const& alignment, float textSize, Rgba8 const& tint);
	void FittedLabel(AABB2 const& bounds, std::string const& text); // Centered, and smaller if it's too wide
	void FittedLabel(AABB2 const& bounds, std::string const& text, Vec2 const& alignment, float padding, Rgba8 const& tint);
	void Image(AABB2 const& bounds, GridSpriteSheet const& spriteSheet, int spriteIndex, Rgba8 const& tint); // As big as fits without stretching
	void ProgressBar(AABB2 const& bounds, float fraction, std::string const& text); // Full at 1
	void ProgressBar(AABB2 const& bounds, float fraction, std::string const& text, Rgba8 const& fillTint);
	bool Button(UIID const& id, AABB2 const& bounds, std::string const& text, UIButtonParams const& params = UIButtonParams()); // True if clicked

	// These change the value for you, and return true if they did
	bool Toggle(UIID const& id, AABB2 const& bounds, bool& value); // On or Off
	bool Slider(UIID const& id, AABB2 const& bounds, float& value, float minValue, float maxValue);
	bool Selector(UIID const& id, AABB2 const& bounds, std::vector<std::string> const& options, int& selectedIndex); // < Option >

	// Shows text next to the bounds, while the mouse is on them. Add it after anything it could cover.
	void Tooltip(AABB2 const& bounds, std::string const& text);

	// Widgets added while this is false are drawn, but ignore the mouse and hotkeys. True again every BeginFrame.
	void SetIsInteractive(bool isInteractive);

	// Key code of the first key pressed this frame, or 0. For things like picking a hotkey, UIButtonParams::m_hotkey is simpler
	int GetKeyJustPressed() const;

	AABB2 GetBounds() const; // The whole screen, in UI units
	Vec2 GetMousePosition() const;
	float GetTextWidth(std::string const& text) const; // At the style's text size
	UIDrawList const& GetDrawList() const;

	// Whether a mouse position (see InputEvent::GetMouseClientRelativePosition) is on a panel or button added since the last
	// BeginFrame. The game should ignore clicks that are.
	bool IsPointOverUI(Vec2 const& mouseClientRelativePosition) const;

public:

	UIStyle m_style;

private:

	void CheckIDIsUnique(UIID const& id, std::string const& text);
	bool CanInteract() const;
	int AddButton(UIID const& id, AABB2 const& bounds, std::string const& text, Rgba8 const& normalTint, UIButtonParams const& params);
	int CountClicks(UIID const& id, AABB2 const& bounds, UIButtonParams const& params);
	bool UpdateSlider(UIID const& id, AABB2 const& bounds, float& out_mouseX);
	Vec2 GetUIPosition(Vec2 const& mouseClientRelativePosition) const;

private:

	InputSystem const* m_input = nullptr; // Only between BeginFrame and EndFrame
	Font const* m_font = nullptr;
	Camera m_camera;
	UIDrawList m_drawList;

	Vec2 m_dims = Vec2(1920.f, 1080.f);
	Vec2 m_mousePosition = Vec2(0.f, 0.f);
	bool m_hasFocus = false;
	bool m_isInteractive = true;
	std::vector<AABB2> m_solidBounds; // Everything that IsPointOverUI counts

	// The button or slider that the mouse went down on and hasn't come up from yet. Next frame's is built up separately, so
	// one that stops being added is forgotten, and the order that they're added in doesn't matter.
	UIID m_pressedID;
	UIID m_nextPressedID;

#if defined(_DEBUG)
	std::vector<UIID> m_frameIDs; // To catch two buttons with the same ID
#endif
};
