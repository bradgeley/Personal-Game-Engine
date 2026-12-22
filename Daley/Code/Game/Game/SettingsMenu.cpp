// Bradley Christensen - 2022-2026
#include "SettingsMenu.h"
#include "UserSettings.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Input/InputUtils.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/UI/UIContext.h"
#include "Engine/UI/UILayout.h"
#include "Engine/Window/Window.h"
#include <algorithm>
#include <string>
#include <vector>



static constexpr float ROW_HEIGHT = 55.f;
static constexpr float ROW_GAP = 10.f;
static constexpr float KEY_ROW_HEIGHT = 48.f;
static constexpr float KEY_ROW_GAP = 8.f;
static constexpr int NUM_KEY_COLUMNS = 2;
static Rgba8 const NO_KEY_TINT = Rgba8(130, 40, 40, 230);
static Rgba8 const NO_KEY_HOVERED_TINT = Rgba8(165, 60, 60, 240);



//----------------------------------------------------------------------------------------------------------------------
// Adds the setting's name to the left side of the next row, and returns the right side for whatever changes it
//
static AABB2 AddRow(UIContext& ui, AABB2& column, std::string const& name)
{
	AABB2 row = UILayout::CutTop(column, ROW_HEIGHT, ROW_GAP);
	AABB2 const control = UILayout::CutRight(row, row.GetWidth() * 0.5f);
	ui.Label(row, name, Font::AlignLeftCenter);
	return control;
}



//----------------------------------------------------------------------------------------------------------------------
static bool AddWindowModeRow(UIContext& ui, AABB2& column, WindowMode& windowMode)
{
	std::vector<std::string> options;
	for (int modeIndex = 0; modeIndex < static_cast<int>(WindowMode::Count); ++modeIndex)
	{
		options.emplace_back(GetWindowModeName(static_cast<WindowMode>(modeIndex)));
	}

	int selectedIndex = static_cast<int>(windowMode);
	if (!ui.Selector("WindowMode", AddRow(ui, column, "Window Mode"), options, selectedIndex))
	{
		return false;
	}

	windowMode = static_cast<WindowMode>(selectedIndex);
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
static bool AddMaxFPSRow(UIContext& ui, AABB2& column, int& maxFPS)
{
	std::vector<int> choices = { 30, 60, 90, 120, 144, 165, 240, 0 }; // 0 means no cap
	if (std::find(choices.begin(), choices.end(), maxFPS) == choices.end())
	{
		choices.push_back(maxFPS); // Set from the console, or by editing the file
	}

	std::vector<std::string> options;
	for (int const choice : choices)
	{
		options.push_back(choice == 0 ? "No Cap" : StringUtils::StringF("%d", choice));
	}

	int selectedIndex = static_cast<int>(std::find(choices.begin(), choices.end(), maxFPS) - choices.begin());
	if (!ui.Selector("MaxFPS", AddRow(ui, column, "Max FPS"), options, selectedIndex))
	{
		return false;
	}

	maxFPS = choices[selectedIndex];
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// The backends built into this exe. Default shows as the one running, so picking from the list always saves a real one.
//
static bool AddRendererRow(UIContext& ui, AABB2& column, RendererBackend& backend)
{
	std::vector<RendererBackend> choices;
	RendererBackend const candidates[] = { RendererBackend::D3D11, RendererBackend::Vulkan };
	for (RendererBackend const candidate : candidates)
	{
		if (RendererUtils::IsBackendCompiledIn(candidate))
		{
			choices.push_back(candidate);
		}
	}
	if (choices.size() < 2)
	{
		return false; // Nothing to pick between, like on the web
	}

	RendererBackend const shownBackend = (backend == RendererBackend::Default) ? g_renderer->GetBackend() : backend;
	std::vector<std::string> options;
	for (RendererBackend const choice : choices)
	{
		options.emplace_back(RendererUtils::GetBackendName(choice));
	}

	int selectedIndex = static_cast<int>(std::find(choices.begin(), choices.end(), shownBackend) - choices.begin());
	selectedIndex = std::min(selectedIndex, static_cast<int>(choices.size()) - 1);
	std::string const rowName = (shownBackend == g_renderer->GetBackend()) ? "Renderer" : "Renderer (on restart)";
	if (!ui.Selector("Renderer", AddRow(ui, column, rowName), options, selectedIndex))
	{
		return false;
	}

	backend = choices[selectedIndex];
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Returns true if anything changed, same as AddControlsTab
//
static bool AddGeneralTab(UIContext& ui, AABB2& column, UserSettings& settings)
{
	bool didChange = false;
	didChange |= AddWindowModeRow(ui, column, settings.m_windowMode);
	didChange |= ui.Toggle("VSync", AddRow(ui, column, "VSync"), settings.m_isVSyncOn);
	didChange |= ui.Toggle("MSAA", AddRow(ui, column, "Anti-Aliasing"), settings.m_isMSAAOn);
	didChange |= AddMaxFPSRow(ui, column, settings.m_maxFPS);
	didChange |= AddRendererRow(ui, column, settings.m_rendererBackend);
	didChange |= ui.Toggle("Music", AddRow(ui, column, "Music"), settings.m_isMusicOn);

	std::string const volumeName = StringUtils::StringF("Music Volume: %.0f%%", settings.m_musicVolume * 100.f);
	didChange |= ui.Slider("MusicVolume", AddRow(ui, column, volumeName), settings.m_musicVolume, 0.f, 1.f);

	std::string const sfxVolumeName = StringUtils::StringF("SFX Volume: %.0f%%", settings.m_sfxVolume * 100.f);
	didChange |= ui.Slider("SfxVolume", AddRow(ui, column, sfxVolumeName), settings.m_sfxVolume, 0.f, 1.f);

	didChange |= ui.Toggle("AutoSave", AddRow(ui, column, "Auto Save"), settings.m_isAutoSaveOn);
	didChange |= ui.Toggle("CombatText", AddRow(ui, column, "Combat Text"), settings.m_isCombatTextOn);
	didChange |= ui.Toggle("AutoOpenModifiers", AddRow(ui, column, "Auto Open Modifiers"), settings.m_isAutoOpenModifiersOn);
	return didChange;
}



//----------------------------------------------------------------------------------------------------------------------
// While waiting for a key, uses the one pressed this frame. If it can't be used, keeps waiting for another.
//
static bool UpdateRebinding(UIContext const& ui, SettingsMenuState& menu, KeyBindings& keyBindings)
{
	int const key = ui.GetKeyJustPressed();
	if (menu.m_actionToRebind == GameAction::Count || key == 0)
	{
		return false;
	}

	menu.m_rebindError.clear();
	if (key == static_cast<int>(KeyCode::Escape))
	{
		menu.m_actionToRebind = GameAction::Count;
		return false;
	}
	if (!keyBindings.TryRebind(menu.m_actionToRebind, key, menu.m_rebindError))
	{
		return false;
	}
	menu.m_actionToRebind = GameAction::Count;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// The action's name, and a button with its key. Clicking the button waits for a new key, or stops waiting for one.
// The button is red if the action has no key, which happens when its key is given to another action.
//
static void AddKeyRow(UIContext& ui, AABB2 row, SettingsMenuState& menu, KeyBindings const& keyBindings, GameAction action)
{
	bool const isWaitingForKey = menu.m_actionToRebind == action;
	std::string keyText = keyBindings.GetKeyText(action);
	Rgba8 const normalButtonTint = ui.m_style.m_buttonTint;
	Rgba8 const normalHoveredTint = ui.m_style.m_buttonHoveredTint;
	if (keyText.empty())
	{
		keyText = "None";
		ui.m_style.m_buttonTint = NO_KEY_TINT;
		ui.m_style.m_buttonHoveredTint = NO_KEY_HOVERED_TINT;
	}

	AABB2 const buttonBounds = UILayout::CutRight(row, row.GetWidth() * 0.4f);
	ui.Label(row, KeyBindings::GetDisplayName(action), Font::AlignLeftCenter);

	UIButtonParams params;
	params.m_isSelected = isWaitingForKey;
	params.m_isClickedOnPress = true; // So a key pressed before letting go of the mouse still counts
	if (ui.Button(UIID("KeyBinding", static_cast<int>(action)), buttonBounds, isWaitingForKey ? "Press a key" : keyText, params))
	{
		menu.m_actionToRebind = isWaitingForKey ? GameAction::Count : action;
		menu.m_rebindError.clear();
	}
	ui.m_style.m_buttonTint = normalButtonTint;
	ui.m_style.m_buttonHoveredTint = normalHoveredTint;
}



//----------------------------------------------------------------------------------------------------------------------
static bool AddControlsTab(UIContext& ui, AABB2& column, SettingsMenuState& menu, KeyBindings& keyBindings)
{
	bool didChange = UpdateRebinding(ui, menu, keyBindings);

	// Fills the left column first
	constexpr int numActions = static_cast<int>(GameAction::Count);
	constexpr int rowsPerColumn = (numActions + NUM_KEY_COLUMNS - 1) / NUM_KEY_COLUMNS;
	constexpr float keyRowStride = KEY_ROW_HEIGHT + KEY_ROW_GAP;
	AABB2 const keyArea = UILayout::CutTop(column, static_cast<float>(rowsPerColumn) * keyRowStride, KEY_ROW_GAP);
	for (int columnIndex = 0; columnIndex < NUM_KEY_COLUMNS; ++columnIndex)
	{
		AABB2 keyColumn = UILayout::GetColumn(keyArea, columnIndex, NUM_KEY_COLUMNS, 50.f);
		for (int rowIndex = 0; rowIndex < rowsPerColumn; ++rowIndex)
		{
			int const actionIndex = columnIndex * rowsPerColumn + rowIndex;
			if (actionIndex < numActions)
			{
				AABB2 const row = UILayout::CutTop(keyColumn, KEY_ROW_HEIGHT, KEY_ROW_GAP);
				AddKeyRow(ui, row, menu, keyBindings, static_cast<GameAction>(actionIndex));
			}
		}
	}

	AABB2 bottomRow = UILayout::CutTop(column, ROW_HEIGHT);
	if (ui.Button("ResetKeyBindings", UILayout::CutRight(bottomRow, 300.f, 20.f), "Reset to Defaults"))
	{
		keyBindings.ResetToDefaults();
		menu.m_actionToRebind = GameAction::Count;
		menu.m_rebindError.clear();
		didChange = true;
	}

	if (!menu.m_rebindError.empty())
	{
		ui.FittedLabel(bottomRow, menu.m_rebindError, Font::AlignLeftCenter, 0.f, Rgba8::Red);
	}
	else
	{
		bool const isWaitingForKey = menu.m_actionToRebind != GameAction::Count;
		std::string const helpText = isWaitingForKey ? "Press a key, or Esc to cancel" : "Click a key to change it";
		ui.FittedLabel(bottomRow, helpText, Font::AlignLeftCenter, 0.f, ui.m_style.m_textTint);
	}
	return didChange;
}



//----------------------------------------------------------------------------------------------------------------------
static void AddTabButtons(UIContext& ui, AABB2 const& row, SettingsMenuState& menu)
{
	constexpr int numTabs = static_cast<int>(SettingsTab::Count);
	char const* const tabNames[numTabs] = { "General", "Controls" };
	for (int tabIndex = 0; tabIndex < numTabs; ++tabIndex)
	{
		SettingsTab const tab = static_cast<SettingsTab>(tabIndex);
		UIButtonParams params;
		params.m_isSelected = menu.m_tab == tab;
		if (ui.Button(UIID("SettingsTab", tabIndex), UILayout::GetColumn(row, tabIndex, numTabs, 20.f), tabNames[tabIndex], params))
		{
			menu.m_tab = tab;
			menu.m_actionToRebind = GameAction::Count;
			menu.m_rebindError.clear();
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
SettingsMenuResult SettingsMenu::Update(UIContext& ui, SettingsMenuState& menu, UserSettings& settings)
{
	SettingsMenuResult result;

	// From before this frame's keys are handled, so the Escape that cancels changing a key doesn't also close the menu
	bool const wasWaitingForKey = menu.m_actionToRebind != GameAction::Count;

	AABB2 column = UILayout::Anchor(ui.GetBounds(), Vec2(1000.f, 1050.f), Font::AlignCentered);
	ui.Panel(column);
	column.Squeeze(40.f);

	ui.Label(UILayout::CutTop(column, 70.f, 15.f), "Settings", Font::AlignCentered, 60.f, Rgba8::AliceBlue);
	AddTabButtons(ui, UILayout::CutTop(column, 60.f, 25.f), menu);

	UIButtonParams backParams;
	backParams.m_hotkey = wasWaitingForKey ? 0 : static_cast<int>(KeyCode::Escape);
	result.m_didClose = ui.Button("Back", UILayout::CutBottom(column, 70.f), "Back (Esc)", backParams);

	if (menu.m_tab == SettingsTab::Controls)
	{
		result.m_didChange = AddControlsTab(ui, column, menu, settings.m_keyBindings);
	}
	else
	{
		result.m_didChange = AddGeneralTab(ui, column, settings);
	}
	return result;
}
