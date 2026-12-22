// Bradley Christensen - 2022-2026
#pragma once
#include "KeyBindings.h"
#include <cstdint>
#include <string>



class UIContext;
struct UserSettings;



//----------------------------------------------------------------------------------------------------------------------
enum class SettingsTab : uint8_t
{
	General,
	Controls,
	Count
};



//----------------------------------------------------------------------------------------------------------------------
// What the menu remembers between frames. Make a new one whenever the menu is opened
//
struct SettingsMenuState
{
	SettingsTab m_tab = SettingsTab::General;
	GameAction m_actionToRebind = GameAction::Count; // Waiting for the player to press its new key. Count if none
	std::string m_rebindError; // Why the last key pressed couldn't be used
};



//----------------------------------------------------------------------------------------------------------------------
struct SettingsMenuResult
{
	bool m_didChange = false;
	bool m_didClose = false;
};



//----------------------------------------------------------------------------------------------------------------------
// Settings Menu
//
// Adds the settings screen to the UI, in the middle of the screen. Call it every frame that the screen is open.
//
// Only changes the settings passed in. It's up to the caller to make them the real ones and apply them, because that can't
// be done everywhere: changing the window mode has to happen on the main thread.
//
namespace SettingsMenu
{
	SettingsMenuResult Update(UIContext& ui, SettingsMenuState& menu, UserSettings& settings);
}
