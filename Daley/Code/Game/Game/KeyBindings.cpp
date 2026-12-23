// Bradley Christensen - 2022-2026
#include "KeyBindings.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Input/InputUtils.h"



//----------------------------------------------------------------------------------------------------------------------
struct GameActionDef
{
	GameAction m_action = GameAction::Count;
	char const* m_xmlName = ""; // In the settings file, so changing one loses the player's key for it
	char const* m_displayName = "";
	int m_defaultKey = KeyBindings::NO_KEY;
};



//----------------------------------------------------------------------------------------------------------------------
static constexpr GameActionDef s_actionDefs[] = {
	{ GameAction::PanUp,				"panUp",				"Pan Up",			'W' },
	{ GameAction::PanLeft,				"panLeft",				"Pan Left",			'A' },
	{ GameAction::PanDown,				"panDown",				"Pan Down",			'S' },
	{ GameAction::PanRight,				"panRight",				"Pan Right",		'D' },
	{ GameAction::Tower0,				"wall",					"Wall",				'T' },
	{ GameAction::Tower1,				"tower1",				"Tower 1",			'Q' },
	{ GameAction::Tower2,				"tower2",				"Tower 2",			'E' },
	{ GameAction::Tower3,				"tower3",				"Tower 3",			'R' },
	{ GameAction::Tower4,				"tower4",				"Tower 4",			'Y' },
	{ GameAction::Topping0,				"topping1",				"Topping 1",		'C' },
	{ GameAction::Topping1,				"topping2",				"Topping 2",		'V' },
	{ GameAction::Topping2,				"topping3",				"Topping 3",		'B' },
	{ GameAction::SellTower,			"sell",					"Sell Tower",		'Z' },
	{ GameAction::CycleTargetPriority,	"targetPriority",		"Target Priority",	'F' },
	{ GameAction::Pause,				"pause",				"Pause",			static_cast<int>(KeyCode::Space) },
	{ GameAction::AdvanceFrame,			"advanceFrame",			"Advance Frame",	static_cast<int>(KeyCode::Enter) },
	{ GameAction::SpeedUp,				"speedUp",				"Speed Up",			static_cast<int>(KeyCode::Plus) },
	{ GameAction::SlowDown,				"slowDown",				"Slow Down",		static_cast<int>(KeyCode::Minus) },
	{ GameAction::ToggleModifiers,		"modifiers",			"Modifiers",		'M' },
	{ GameAction::ModifierChoice0,		"modifierChoice1",		"Pick Modifier 1",	'1' },
	{ GameAction::ModifierChoice1,		"modifierChoice2",		"Pick Modifier 2",	'2' },
	{ GameAction::ModifierChoice2,		"modifierChoice3",		"Pick Modifier 3",	'3' },
	{ GameAction::ToggleHud,			"toggleHud",			"Toggle HUD",		'H' },
};
static constexpr int NUM_ACTIONS = static_cast<int>(GameAction::Count);
static constexpr char const* NO_KEY_XML_NAME = "None";



//----------------------------------------------------------------------------------------------------------------------
static constexpr bool AreActionDefsInOrder()
{
	for (int actionIndex = 0; actionIndex < NUM_ACTIONS; ++actionIndex)
	{
		if (s_actionDefs[actionIndex].m_action != static_cast<GameAction>(actionIndex))
		{
			return false;
		}
	}
	return true;
}
static_assert(sizeof(s_actionDefs) / sizeof(s_actionDefs[0]) == NUM_ACTIONS, "s_actionDefs needs exactly one def for each GameAction");
static_assert(AreActionDefsInOrder(), "s_actionDefs has to be in the same order as GameAction");
static_assert(static_cast<int>(GameAction::Tower4) - static_cast<int>(GameAction::Tower0) == StaticGameSettings::s_flavorLimit, "Needs an action for walls and one for each flavor");
static_assert(static_cast<int>(GameAction::Topping2) - static_cast<int>(GameAction::Topping0) + 1 == StaticGameSettings::s_toppingUnlockLimit, "Needs an action for each topping that can be unlocked");



//----------------------------------------------------------------------------------------------------------------------
// Returns false if it can never be used, with the reason to show the player
//
static bool IsKeyAllowed(int key, std::string& out_error)
{
	if (InputUtils::IsModifierKey(key))
	{
		out_error = "Modifier keys can't be used";
		return false;
	}

	std::string const keyName = InputUtils::GetKeyName(key);
	if (keyName.empty())
	{
		out_error = "That key can't be used";
		return false;
	}

	switch (static_cast<KeyCode>(key))
	{
		case KeyCode::Escape:
		case KeyCode::Tilde:
		case KeyCode::Up:
		case KeyCode::Down:
		case KeyCode::Left:
		case KeyCode::Right:
			out_error = StringUtils::StringF("%s is reserved", keyName.c_str());
			return false;
		default:
			return true;
	}
}



//----------------------------------------------------------------------------------------------------------------------
KeyBindings::KeyBindings()
{
	ResetToDefaults();
}



//----------------------------------------------------------------------------------------------------------------------
void KeyBindings::ResetToDefaults()
{
	for (int actionIndex = 0; actionIndex < NUM_ACTIONS; ++actionIndex)
	{
		m_keys[actionIndex] = s_actionDefs[actionIndex].m_defaultKey;
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The file can be edited by hand, so keys that can't be used or are there twice count as missing. The keys in the file go
// first, then anything missing gets its default if that's still free.
//
void KeyBindings::ReadFromXml(XmlElement const& element)
{
	m_keys.fill(NO_KEY);

	std::array<bool, NUM_ACTIONS> isMissing = {};
	for (int actionIndex = 0; actionIndex < NUM_ACTIONS; ++actionIndex)
	{
		char const* keyName = element.Attribute(s_actionDefs[actionIndex].m_xmlName);
		if (keyName == nullptr)
		{
			isMissing[actionIndex] = true;
			continue;
		}
		if (std::string(keyName) == NO_KEY_XML_NAME)
		{
			continue;
		}

		int const key = InputUtils::GetKeyFromName(keyName);
		std::string error;
		bool const isTaken = GetActionWithKey(key) != GameAction::Count;
		isMissing[actionIndex] = isTaken || !TryRebind(static_cast<GameAction>(actionIndex), key, error);
	}

	for (int actionIndex = 0; actionIndex < NUM_ACTIONS; ++actionIndex)
	{
		int const defaultKey = s_actionDefs[actionIndex].m_defaultKey;
		if (isMissing[actionIndex] && GetActionWithKey(defaultKey) == GameAction::Count)
		{
			m_keys[actionIndex] = defaultKey;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void KeyBindings::WriteToXml(XmlElement& element) const
{
	for (int actionIndex = 0; actionIndex < NUM_ACTIONS; ++actionIndex)
	{
		int const key = m_keys[actionIndex];
		std::string const keyName = (key == NO_KEY) ? NO_KEY_XML_NAME : InputUtils::GetKeyName(key);
		element.SetAttribute(s_actionDefs[actionIndex].m_xmlName, keyName.c_str());
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool KeyBindings::operator==(KeyBindings const& other) const
{
	return m_keys == other.m_keys;
}



//----------------------------------------------------------------------------------------------------------------------
int KeyBindings::GetKey(GameAction action) const
{
	return m_keys[static_cast<size_t>(action)];
}



//----------------------------------------------------------------------------------------------------------------------
std::string KeyBindings::GetKeyText(GameAction action) const
{
	return InputUtils::GetKeyName(GetKey(action));
}



//----------------------------------------------------------------------------------------------------------------------
std::string KeyBindings::AddKeyToText(std::string const& text, GameAction action) const
{
	std::string const keyText = GetKeyText(action);
	return keyText.empty() ? text : text + " (" + keyText + ")";
}



//----------------------------------------------------------------------------------------------------------------------
GameAction KeyBindings::GetActionWithKey(int key) const
{
	for (int actionIndex = 0; actionIndex < NUM_ACTIONS; ++actionIndex)
	{
		if (key != NO_KEY && m_keys[actionIndex] == key)
		{
			return static_cast<GameAction>(actionIndex);
		}
	}
	return GameAction::Count;
}



//----------------------------------------------------------------------------------------------------------------------
bool KeyBindings::TryRebind(GameAction action, int key, std::string& out_error)
{
	if (!IsKeyAllowed(key, out_error))
	{
		return false;
	}

	GameAction const actionWithKey = GetActionWithKey(key);
	if (actionWithKey != GameAction::Count)
	{
		m_keys[static_cast<size_t>(actionWithKey)] = NO_KEY;
	}

	m_keys[static_cast<size_t>(action)] = key;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
char const* KeyBindings::GetDisplayName(GameAction action)
{
	return s_actionDefs[static_cast<size_t>(action)].m_displayName;
}



//----------------------------------------------------------------------------------------------------------------------
GameAction KeyBindings::GetTowerAction(int towerIndex)
{
	return static_cast<GameAction>(static_cast<int>(GameAction::Tower0) + towerIndex);
}



//----------------------------------------------------------------------------------------------------------------------
GameAction KeyBindings::GetToppingAction(int toppingIndex)
{
	return static_cast<GameAction>(static_cast<int>(GameAction::Topping0) + toppingIndex);
}



//----------------------------------------------------------------------------------------------------------------------
GameAction KeyBindings::GetModifierChoiceAction(int choiceIndex)
{
	return static_cast<GameAction>(static_cast<int>(GameAction::ModifierChoice0) + choiceIndex);
}
