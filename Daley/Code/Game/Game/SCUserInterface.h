// Bradley Christensen - 2022-2026
#pragma once
#include "SettingsMenu.h"
#include "TargetPriority.h"
#include "UserSettings.h"
#include "Engine/Assets/AssetID.h"
#include "Engine/Core/Name.h"
#include "Engine/UI/UIContext.h"
#include <optional>
#include <unordered_map>



//----------------------------------------------------------------------------------------------------------------------
// What the player clicked this frame. SInput does what they ask for, so that clicking a button and pressing its key do
// exactly the same thing.
//
struct UserInterfaceRequests
{
	bool m_speedUp = false;
	bool m_slowDown = false;
	bool m_toggleModifierChoice = false;
	bool m_resume = false;				// Close the pause menu
	bool m_save = false;
	bool m_exitToMainMenu = false;
	bool m_leaveFinishedMission = false;	// After victory or defeat
	int m_towerIndex = -1;		// Index into RunData::m_placeableTowers, -1 if none
	int m_toppingIndex = -1;	// Index into RunData::m_unlockedToppings, -1 if none
	int m_modifierChoice = -1;	// Index into RunData::m_modifierChoices, -1 if none
	int m_modifierReroll = -1;	// Index into RunData::m_modifierChoices of a card to reroll, -1 if none
	int m_modifierBanish = -1;	// Index into RunData::m_modifierChoices of a card to banish, -1 if none
	std::optional<TargetPriority> m_targetPriority; // For the pinned tower
};



//----------------------------------------------------------------------------------------------------------------------
class SCUserInterface
{
public:

	UIContext m_ui;											// Built by SGameUI, drawn by SRenderGameUI
	UserInterfaceRequests m_requests;						// Updated by SGameUI
	std::unordered_map<Name, AssetID> m_spriteSheets;		// Owned by SGameUI: one ref per sheet, released on Shutdown

	bool m_isPauseMenuOpen = false;							// Updated by SInput
	bool m_isSettingsOpen = false;							// Updated by SGameUI. In place of the pause menu's buttons
	SettingsMenuState m_settingsMenu;						// Updated by SGameUI

	// Set by SGameUI. TowerDefenseState applies them once the frame is over, then clears it. Systems can't, because they run on
	// other threads, and changing the window mode has to happen on the main thread.
	std::optional<UserSettings> m_changedSettings;
};
