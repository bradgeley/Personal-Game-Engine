// Bradley Christensen - 2022-2026
#pragma once



class UIContext;
struct UserSettings;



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
	SettingsMenuResult Update(UIContext& ui, UserSettings& settings);
}
