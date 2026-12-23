// Bradley Christensen - 2022-2026
#pragma once
#include "GameCommon.h"
#include "Engine/Core/XmlUtils.h"
#include <array>
#include <cstdint>
#include <string>



//----------------------------------------------------------------------------------------------------------------------
// Everything with a key that the player can change. Towers, toppings and modifier choices have to stay in
// order, see KeyBindings::GetTowerAction, GetToppingAction and GetModifierChoiceAction.
//
enum class GameAction : uint8_t
{
	PanUp,
	PanLeft,
	PanDown,
	PanRight,
	Tower0, // Walls
	Tower1,
	Tower2,
	Tower3,
	Tower4,
	Topping0,
	Topping1,
	Topping2,
	SellTower,
	CycleTargetPriority,
	Pause,
	AdvanceFrame,
	SpeedUp,
	SlowDown,
	ToggleModifiers,
	ModifierChoice0,
	ModifierChoice1,
	ModifierChoice2,
	ToggleHud,
	Count
};



//----------------------------------------------------------------------------------------------------------------------
// Key Bindings
//
// Which key does each action. Part of UserSettings. No two actions can have the same key.
//
// Escape, the arrow keys, the dev console's key and modifier keys can't be used. Escape always backs out of things, and the
// arrow keys always pan the camera, so the game can still be played with any bindings.
//
// To add an action: add it to GameAction and to s_actionDefs. Files from before it existed use its default key, unless the
// player already uses that for something else, then it starts without a key.
//
struct KeyBindings
{
	static constexpr int NO_KEY = 0;

	KeyBindings();

	void ResetToDefaults();
	void ReadFromXml(XmlElement const& element);
	void WriteToXml(XmlElement& element) const;
	bool operator==(KeyBindings const& other) const;

	int GetKey(GameAction action) const; // NO_KEY never counts as pressed
	std::string GetKeyText(GameAction action) const; // Empty if it has no key
	std::string AddKeyToText(std::string const& text, GameAction action) const; // "Sell" -> "Sell (Z)"
	GameAction GetActionWithKey(int key) const; // Count if there isn't one

	// If another action has the key, that action is left without one. Does nothing and returns false if the key can't be used,
	// with the reason to show the player.
	bool TryRebind(GameAction action, int key, std::string& out_error);

	static char const* GetDisplayName(GameAction action);
	static GameAction GetTowerAction(int towerIndex); // Index into RunData::m_placeableTowers
	static GameAction GetToppingAction(int toppingIndex); // Index into RunData::m_unlockedToppings
	static GameAction GetModifierChoiceAction(int choiceIndex); // Index into RunData::m_modifierChoices

private:

	std::array<int, static_cast<size_t>(GameAction::Count)> m_keys = {}; // Key codes, or NO_KEY
};
