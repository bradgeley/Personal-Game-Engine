// Bradley Christensen - 2022-2026
#include "SGameUI.h"
#include "AttributeDef.h"
#include "AttributeSet.h"
#include "CAbility.h"
#include "CEnemy.h"
#include "CHealth.h"
#include "CEntityName.h"
#include "CommonNames.h"
#include "CPlaceable.h"
#include "CTags.h"
#include "CTime.h"
#include "CTower.h"
#include "DamageRules.h"
#include "EntityDef.h"
#include "FlavorDef.h"
#include "GameCommon.h"
#include "GameState.h"
#include "HealthBarIconDef.h"
#include "RunModifierDef.h"
#include "SCAssetManager.h"
#include "SCGameState.h"
#include "SCInputSystem.h"
#include "SCRenderer.h"
#include "SCRunData.h"
#include "SCUserInterface.h"
#include "SCWaves.h"
#include "SCWindow.h"
#include "SCWorld.h"
#include "SettingsMenu.h"
#include "SInput.h"
#include "ToppingDef.h"
#include "TowerVeterancy.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Input/InputUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/UI/UILayout.h"



static constexpr float HUD_PADDING = 20.f;

// The towers and toppings in the top left
static constexpr float BUILD_BAR_WIDTH = 420.f;
static constexpr float BUILD_BAR_ROW_HEIGHT = 50.f;
static constexpr float BUILD_BAR_ROW_GAP = 5.f;
static constexpr float BUILD_BAR_PADDING = 10.f;
static constexpr float BUILD_BAR_ICON_PADDING = 5.f;
static constexpr float BUILD_BAR_GAP = 10.f; // Between the towers and the toppings
static Name const TOPPING_ICON_FLAVOR = Name("Vanilla");

// The pause menu's list of modifiers
static constexpr float MODIFIER_ROW_HEIGHT = 40.f;
static constexpr float MODIFIER_LIST_PADDING = 20.f;
static constexpr float MODIFIER_LIST_TITLE_HEIGHT = 60.f;

// The tower and enemy cards in the bottom right
static constexpr float INSPECTION_CARD_WIDTH = 380.f;
static constexpr float INSPECTION_CARD_ROW_HEIGHT = 36.f;
static constexpr float INSPECTION_CARD_TITLE_HEIGHT = 50.f;
static constexpr float INSPECTION_CARD_TITLE_TEXT_SIZE = 40.f;
static constexpr float INSPECTION_CARD_SECTION_GAP = 14.f;
static constexpr float INSPECTION_CARD_FOOTER_HEIGHT = 24.f;
static constexpr float INSPECTION_CARD_FOOTER_TEXT_SIZE = 20.f;
static Rgba8 const MAGIC_ENEMY_TEXT_TINT = Rgba8(120, 160, 255, 255); // Lighter than the magic outline, to read on the dark card
static constexpr float SWIRL_ROW_HEIGHT = 30.f; // Toppings and both labels are the same size
static constexpr float SWIRL_ROW_INDENT = 30.f;
static constexpr float SWIRL_TEXT_SIZE = 24.f;
static constexpr float ENEMY_STATUS_ICON_GAP = 10.f;
static constexpr float ENEMY_STATUS_ICON_PADDING = 3.f;
static constexpr float MIN_SHOWN_VULNERABILITY_MULTIPLIER = 1.005f; // Any lower would read as 1.00x
static Name const ICONS_SPRITE_SHEET = Name("Data/SpriteSheets/Icons.xml");
static Name const HEALTH_BAR_ICONS_SPRITE_SHEET = Name("Data/SpriteSheets/HealthBarIcons.xml");
static Rgba8 const VETERANCY_BAR_TINT = Rgba8(230, 180, 40, 230);
static constexpr float VETERANCY_LEVEL_LABEL_WIDTH = 56.f;
static constexpr float TARGET_PRIORITY_BUTTON_WIDTH = 64.f;
static constexpr float TARGET_PRIORITY_BUTTON_GAP = 4.f;



//----------------------------------------------------------------------------------------------------------------------
struct TowerStat
{
	std::string m_label;
	std::string m_value;
	std::string m_tooltip;
};



//----------------------------------------------------------------------------------------------------------------------
// The row under the mouse on an inspection card, and what its tooltip says
//
struct InspectionCardHover
{
	AABB2 m_row;
	std::string m_tooltip;
};



//----------------------------------------------------------------------------------------------------------------------
void SGameUI::Startup()
{
	AddWriteAllDependencies();
}



//----------------------------------------------------------------------------------------------------------------------
void SGameUI::Shutdown() const
{
	SCUserInterface& userInterface = g_ecs->GetSingleton<SCUserInterface>();
	AssetManager& assetManager = *g_ecs->GetSingleton<SCAssetManager>().GetAssetManager();

	for (auto const& [name, assetID] : userInterface.m_spriteSheets)
	{
		assetManager.Release(assetID);
	}
	userInterface.m_spriteSheets.clear();
}



//----------------------------------------------------------------------------------------------------------------------
// Bottom left: experience, gold, health, income and wave
//
static void AddStats(UIContext& ui, Font const& font, RunData const& runData, SCWaves const& waves)
{
	constexpr float experienceBarHeight = 40.f;

	std::string const statsText = StringUtils::StringF("Gold: %.2f\nHealth: %.2f/%.2f (+%.2f/s)\nIncome Timer (%.2f)\nWave %i/%i (%.2f)",
		runData.GetFloatAttribute(AttributeNames::Gold, 0.f),
		runData.GetFloatAttribute(AttributeNames::Health, 0.f),
		runData.GetFloatAttribute(AttributeNames::MaxHealth, 0.f),
		runData.GetFloatAttribute(AttributeNames::HealthRegen, 0.f),
		runData.m_incomeIntervalSecondsRemaining,
		waves.m_currentWaveIndex,
		static_cast<int>(waves.m_waves.size()),
		waves.m_waveTimer.GetRemainingSeconds());

	ExperienceLevelData const levelData = runData.GetCurrentLevelData();
	std::string experienceText = StringUtils::StringF("Level %i", levelData.m_level);
	if (!levelData.m_isMaxLevel)
	{
		experienceText += StringUtils::StringF(" (%.2f%%)", levelData.m_percentIntoLevel * 100.f);
	}

	Vec2 const statsDims = font.GetTextDims(ui.m_style.m_textSize, ui.m_style.m_lineSpacing, statsText);
	Vec2 const panelDims = statsDims + Vec2(HUD_PADDING * 2.f, HUD_PADDING * 3.f + experienceBarHeight);
	AABB2 panel = UILayout::Anchor(ui.GetBounds(), panelDims, Font::AlignBottomLeft);
	ui.Panel(panel);
	panel.Squeeze(HUD_PADDING);

	ui.ProgressBar(UILayout::CutTop(panel, experienceBarHeight, HUD_PADDING), levelData.m_percentIntoLevel, experienceText);
	ui.Label(panel, statsText, Font::AlignTopLeft);
}



//----------------------------------------------------------------------------------------------------------------------
// Loads a sprite sheet once and keeps its ref until Shutdown, instead of adding a ref every frame
//
static GridSpriteSheet const* GetSpriteSheet(SCUserInterface& userInterface, AssetManager& assetManager, Name sheetName)
{
	auto it = userInterface.m_spriteSheets.find(sheetName);
	if (it == userInterface.m_spriteSheets.end())
	{
		AssetID const assetID = assetManager.LoadSynchronous<GridSpriteSheet>(sheetName);
		it = userInterface.m_spriteSheets.emplace(sheetName, assetID).first;
	}
	return assetManager.Get<GridSpriteSheet>(it->second);
}



//----------------------------------------------------------------------------------------------------------------------
// The first frame of an animation
//
static void AddIcon(SCUserInterface& userInterface, AssetManager& assetManager, AABB2 const& bounds, Name sheetName, Name animName, Rgba8 const& tint)
{
	if (sheetName == Name::Invalid)
	{
		return;
	}

	GridSpriteSheet const* spriteSheet = GetSpriteSheet(userInterface, assetManager, sheetName);
	ASSERT_OR_DIE(spriteSheet != nullptr, "SGameUI - Failed to load sprite sheet: " + sheetName.ToString());

	SpriteAnimationDef const* animDef = spriteSheet->GetAnimationDef(animName);
	ASSERT_OR_DIE(animDef != nullptr, "SGameUI - Failed to find animation in sprite sheet: " + animName.ToString());

	userInterface.m_ui.Image(bounds, *spriteSheet, animDef->MakeAnimInstance().GetCurrentSpriteIndex(), tint);
}



//----------------------------------------------------------------------------------------------------------------------
static float GetBuildBarHeight(int numRows)
{
	return static_cast<float>(numRows) * (BUILD_BAR_ROW_HEIGHT + BUILD_BAR_ROW_GAP) - BUILD_BAR_ROW_GAP + BUILD_BAR_PADDING * 2.f;
}



//----------------------------------------------------------------------------------------------------------------------
static std::string GetTowerTooltip(PlaceableTower const& tower, FlavorDef const* flavorDef, bool canAfford)
{
	std::string text;
	if (flavorDef)
	{
		text = StringUtils::StringF("%s\nCost: %.0f gold\nSwirl onto a tower: %.0f gold", flavorDef->m_desc.c_str(), tower.m_cost, StaticGameSettings::s_baseSwirlCost + tower.m_cost);
	}
	else
	{
		text = StringUtils::StringF("Enemies have to walk around it\nCost: %.0f gold", tower.m_cost);
	}

	if (!canAfford)
	{
		text += "\nNot enough gold";
	}
	return text;
}



//----------------------------------------------------------------------------------------------------------------------
// Walls have no flavor, so they show what they look like in the world
//
static void AddTowerIcon(SCUserInterface& userInterface, AssetManager& assetManager, AABB2 const& bounds, PlaceableTower const& tower, FlavorDef const* flavorDef, bool canAfford)
{
	uint8_t const disabledAlpha = userInterface.m_ui.m_style.m_disabledTextTint.a;
	if (flavorDef)
	{
		Rgba8 iconTint = flavorDef->m_tint;
		iconTint.a = canAfford ? iconTint.a : disabledAlpha;
		AddIcon(userInterface, assetManager, bounds, flavorDef->m_spriteSheetName, flavorDef->m_animName, iconTint);
		return;
	}

	EntityDef const* entityDef = EntityDef::GetEntityDef(tower.m_towerName);
	if (entityDef && entityDef->m_animation.has_value())
	{
		Rgba8 iconTint = Rgba8::White;
		iconTint.a = canAfford ? iconTint.a : disabledAlpha;
		AddIcon(userInterface, assetManager, bounds, entityDef->m_animation->m_spriteSheetName, entityDef->m_animation->m_defaultAnimationName, iconTint);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Top left, one button per tower. SInput handles their hotkeys. A tower that costs too much is dimmed, but can still be
// picked, same as with its hotkey. Returns its height.
//
static float AddTowerBar(SCUserInterface& userInterface, AssetManager& assetManager, RunData const& runData, int selectedIndex)
{
	UIContext& ui = userInterface.m_ui;

	int numTowers = 0;
	for (PlaceableTower const& tower : runData.m_placeableTowers)
	{
		if (tower.m_towerName != Name::Invalid)
		{
			++numTowers;
		}
	}
	if (numTowers == 0)
	{
		return 0.f;
	}

	float const panelHeight = GetBuildBarHeight(numTowers);
	AABB2 column = UILayout::Anchor(ui.GetBounds(), Vec2(BUILD_BAR_WIDTH, panelHeight), Font::AlignTopLeft);
	ui.Panel(column);
	column.Squeeze(BUILD_BAR_PADDING);

	for (int towerIndex = 0; towerIndex < static_cast<int>(runData.m_placeableTowers.size()); ++towerIndex)
	{
		PlaceableTower const& tower = runData.m_placeableTowers[towerIndex];
		if (tower.m_towerName == Name::Invalid)
		{
			continue;
		}

		FlavorDef const* flavorDef = FlavorDef::GetFlavorDef(tower.m_flavorName); // null for walls
		bool const canAfford = SInput::CanAffordTower(tower, runData);
		Rgba8 const textTint = canAfford ? ui.m_style.m_textTint : ui.m_style.m_disabledTextTint;

		AABB2 const row = UILayout::CutTop(column, BUILD_BAR_ROW_HEIGHT, BUILD_BAR_ROW_GAP);
		UIButtonParams params;
		params.m_isSelected = towerIndex == selectedIndex;
		if (ui.Button(UIID("Tower", towerIndex), row, "", params))
		{
			userInterface.m_requests.m_towerIndex = towerIndex;
		}

		AABB2 contents = row;
		contents.Squeeze(BUILD_BAR_ICON_PADDING);
		AABB2 const icon = UILayout::CutLeft(contents, contents.GetHeight(), 10.f);
		UILayout::CutRight(contents, 5.f);
		AddTowerIcon(userInterface, assetManager, icon, tower, flavorDef, canAfford);

		Name const displayName = flavorDef ? flavorDef->m_displayName : tower.m_towerName;
		ui.Label(contents, g_userSettings.m_keyBindings.AddKeyToText(displayName.ToCStr(), KeyBindings::GetTowerAction(towerIndex)), Font::AlignLeftCenter, ui.m_style.m_textSize, textTint);
		ui.Label(contents, StringUtils::StringF("%.0f", tower.m_cost), Font::AlignRightCenter, ui.m_style.m_textSize, textTint);
		ui.Tooltip(row, GetTowerTooltip(tower, flavorDef, canAfford));
	}
	return panelHeight;
}



//----------------------------------------------------------------------------------------------------------------------
// On a scoop of ice cream, because the topping's sprite alone is hard to see on the dark buttons and cards
//
static void AddToppingIcon(SCUserInterface& userInterface, AssetManager& assetManager, AABB2 const& bounds, ToppingDef const& toppingDef,
	FlavorDef const* baseFlavorDef, uint8_t alpha = 255)
{
	if (baseFlavorDef)
	{
		Rgba8 scoopTint = baseFlavorDef->m_tint;
		scoopTint.a = alpha;
		AddIcon(userInterface, assetManager, bounds, baseFlavorDef->m_spriteSheetName, baseFlavorDef->m_animName, scoopTint);
	}
	AddIcon(userInterface, assetManager, bounds, toppingDef.m_spriteSheetName, toppingDef.m_towerAnimName, Rgba8(255, 255, 255, alpha));
}



//----------------------------------------------------------------------------------------------------------------------
// Below the towers, one button per unlocked topping. SInput handles their hotkeys, and putting them on towers.
//
static void AddToppingBar(SCUserInterface& userInterface, AssetManager& assetManager, RunData const& runData, int selectedIndex, float towerBarHeight)
{
	UIContext& ui = userInterface.m_ui;

	int const numToppings = runData.GetNumUnlockedToppings();
	if (numToppings == 0)
	{
		return;
	}

	AABB2 area = ui.GetBounds();
	area.maxs.y -= towerBarHeight + BUILD_BAR_GAP;
	AABB2 column = UILayout::Anchor(area, Vec2(BUILD_BAR_WIDTH, GetBuildBarHeight(numToppings)), Font::AlignTopLeft);
	ui.Panel(column);
	column.Squeeze(BUILD_BAR_PADDING);

	float const cost = StaticGameSettings::s_baseToppingCost;
	bool const canAfford = SInput::CanAffordTopping(runData);
	Rgba8 const textTint = canAfford ? ui.m_style.m_textTint : ui.m_style.m_disabledTextTint;
	uint8_t const iconAlpha = canAfford ? static_cast<uint8_t>(255) : ui.m_style.m_disabledTextTint.a;

	for (int toppingIndex = 0; toppingIndex < numToppings; ++toppingIndex)
	{
		ToppingDef const& toppingDef = *runData.GetUnlockedTopping(toppingIndex);

		AABB2 const row = UILayout::CutTop(column, BUILD_BAR_ROW_HEIGHT, BUILD_BAR_ROW_GAP);
		UIButtonParams params;
		params.m_isSelected = toppingIndex == selectedIndex;
		if (ui.Button(UIID("Topping", toppingIndex), row, "", params))
		{
			userInterface.m_requests.m_toppingIndex = toppingIndex;
		}

		AABB2 contents = row;
		contents.Squeeze(BUILD_BAR_ICON_PADDING);
		AABB2 const icon = UILayout::CutLeft(contents, contents.GetHeight(), 10.f);
		UILayout::CutRight(contents, 5.f);
		AddToppingIcon(userInterface, assetManager, icon, toppingDef, FlavorDef::GetFlavorDef(TOPPING_ICON_FLAVOR), iconAlpha);

		std::string const name = g_userSettings.m_keyBindings.AddKeyToText(toppingDef.m_displayName.ToCStr(), KeyBindings::GetToppingAction(toppingIndex));
		ui.Label(contents, name, Font::AlignLeftCenter, ui.m_style.m_textSize, textTint);
		ui.Label(contents, StringUtils::StringF("%.0f", cost), Font::AlignRightCenter, ui.m_style.m_textSize, textTint);

		std::string tooltip = StringUtils::StringF("%s\nCost: %.0f gold\nClick or drag over max level towers. They can't be swirled after that", toppingDef.m_desc.c_str(), cost);
		if (!canAfford)
		{
			tooltip += "\nNot enough gold";
		}
		ui.Tooltip(row, tooltip);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// With the tower's percent multiplier included. Left out if the tower has none.
//
//----------------------------------------------------------------------------------------------------------------------
// The attribute's desc from AttributeDefs.xml, for its row's tooltip
//
static std::string GetAttributeTooltip(Name attribute)
{
	AttributeDef const* def = AttributeDef::GetAttributeDef(attribute);
	return def ? def->m_desc : std::string();
}



//----------------------------------------------------------------------------------------------------------------------
static void AddTowerPayloadStat(std::vector<TowerStat>& out_stats, AbilityAttributes const& attributes, std::string const& label,
	Name attribute, Name multiplierAttribute)
{
	float const value = attributes.GetValue(attribute, 0.f) * (1.f + attributes.GetValue(multiplierAttribute, 0.f));
	if (value > 0.f)
	{
		out_stats.push_back({ label, AttributeUtils::FormatAttribute(attribute, value), GetAttributeTooltip(attribute) });
	}
}



//----------------------------------------------------------------------------------------------------------------------
// What the tower's attack really does: count includes the ability's own on top of the attribute, and stops at maxCount. If
// the ability can't do it (count is negative), shows the attribute, since it would still count after getting a topping.
//
static void AddTowerCountStat(std::vector<TowerStat>& out_stats, AbilityAttributes const& attributes, std::string const& label,
	Name attribute, int count, int maxCount)
{
	int const value = count >= 0 ? count : attributes.GetValue(attribute, 0);
	if (value > 0)
	{
		std::string const valueText = AttributeUtils::FormatAttribute(attribute, value);
		char const* maxSuffix = count >= maxCount ? " (max)" : "";
		out_stats.push_back({ label, StringUtils::StringF("+%s%s", valueText.c_str(), maxSuffix), GetAttributeTooltip(attribute) });
	}
}



//----------------------------------------------------------------------------------------------------------------------
// What the tower has after run modifiers, before each of its attacks scales it
//
static void GetTowerStats(std::vector<TowerStat>& out_stats, CAbility const& ability)
{
	AbilityAttributes const& attributes = ability.m_attributes;
	AddTowerPayloadStat(out_stats, attributes, "Physical", AttributeNames::Physical, AttributeNames::PhysicalMulti);
	AddTowerPayloadStat(out_stats, attributes, "Burn", AttributeNames::Burn, AttributeNames::BurnMulti);
	AddTowerPayloadStat(out_stats, attributes, "Poison", AttributeNames::Poison, AttributeNames::PoisonMulti);
	AddTowerPayloadStat(out_stats, attributes, "Vulnerability", AttributeNames::Vulnerability, AttributeNames::VulnerabilityMulti);
	AddTowerPayloadStat(out_stats, attributes, "Slow", AttributeNames::Slow, AttributeNames::SlowMulti);
	AddTowerPayloadStat(out_stats, attributes, "Haste", AttributeNames::Haste, AttributeNames::HasteMulti);

	float const critChance = attributes.GetValue(AttributeNames::CritChance, 0.f);
	if (critChance > 0.f)
	{
		float const critMultiplier = 1.f + StaticGameSettings::s_baseCritMultiplier + attributes.GetValue(AttributeNames::CritMulti, 0.f);
		std::string const critChanceText = AttributeUtils::FormatAttribute(AttributeNames::CritChance, critChance);
		out_stats.push_back({ "Crit Chance", critChanceText, GetAttributeTooltip(AttributeNames::CritChance) });
		std::string const critMultiplierText = StringUtils::StringF("x%.2f", critMultiplier);
		out_stats.push_back({ "Crit Multiplier", critMultiplierText, GetAttributeTooltip(AttributeNames::CritMulti) });
	}

	int const maxMultishot = StaticGameSettings::s_maxVolleyTargets - 1; // The main target isn't an extra one
	AddTowerCountStat(out_stats, attributes, "Multishot", AttributeNames::Multishot, ability.GetMultishotCount(), maxMultishot);
	AddTowerCountStat(out_stats, attributes, "Chains", AttributeNames::ChainCount, ability.GetChainCount(), StaticGameSettings::s_maxChainTargets);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddFlavorRow(SCUserInterface& userInterface, AssetManager& assetManager, AABB2 const& bounds, FlavorDef const& flavorDef, float textSize)
{
	UIContext& ui = userInterface.m_ui;

	AABB2 row = bounds;
	AABB2 icon = UILayout::CutLeft(row, row.GetHeight(), 10.f);
	icon.Squeeze(3.f);
	AddIcon(userInterface, assetManager, icon, flavorDef.m_spriteSheetName, flavorDef.m_animName, flavorDef.m_tint);
	ui.Label(row, flavorDef.m_displayName.ToString(), Font::AlignLeftCenter, textSize, ui.m_style.m_textTint);
}



//----------------------------------------------------------------------------------------------------------------------
// The hovered row's tooltip is drawn after every row, so it's on top of them
//
static void TrackHoveredRow(UIContext const& ui, AABB2 const& row, std::string const& tooltip, InspectionCardHover& out_hover)
{
	if (!tooltip.empty() && row.IsPointInside(ui.GetMousePosition()))
	{
		out_hover.m_row = row;
		out_hover.m_tooltip = tooltip;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void AddHoveredRowTooltip(UIContext& ui, InspectionCardHover const& hover)
{
	if (!hover.m_tooltip.empty())
	{
		ui.Tooltip(hover.m_row, hover.m_tooltip);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The frame both inspection cards share, in the bottom right. Returns the space left for the card's own rows.
//
// While hovered, the mouse goes through it. Otherwise whatever is behind the card would stop being hovered as soon as the
// card appeared. Once pinned it's solid, so its rows can be hovered for their tooltips, and clicking it doesn't unpin.
//
static AABB2 AddInspectionCardFrame(UIContext& ui, float contentHeight, bool isPinned)
{
	float const cardHeight = contentHeight + INSPECTION_CARD_SECTION_GAP + INSPECTION_CARD_FOOTER_HEIGHT + HUD_PADDING * 2.f;
	AABB2 card = UILayout::Anchor(ui.GetBounds(), Vec2(INSPECTION_CARD_WIDTH, cardHeight), Font::AlignBottomRight);
	if (isPinned)
	{
		ui.Panel(card);
	}
	else
	{
		ui.BackgroundPanel(card);
	}
	card.Squeeze(HUD_PADDING);

	AABB2 const footer = UILayout::CutBottom(card, INSPECTION_CARD_FOOTER_HEIGHT, INSPECTION_CARD_SECTION_GAP);
	char const* footerText = isPinned ? "Pinned (Esc to unpin)" : "Click to pin";
	ui.Label(footer, footerText, Font::AlignLeftCenter, INSPECTION_CARD_FOOTER_TEXT_SIZE, ui.m_style.m_disabledTextTint);
	return card;
}



//----------------------------------------------------------------------------------------------------------------------
// Exp into the current level out of what the level needs, or Max
//
static void AddVeterancyBar(UIContext& ui, AABB2 const& bounds, CTower const& tower)
{
	if (TowerVeterancy::IsMaxLevel(tower.m_veterancyLevel))
	{
		ui.ProgressBar(bounds, 1.f, "Max", VETERANCY_BAR_TINT);
		return;
	}

	float const levelStart = TowerVeterancy::GetExperienceForLevel(tower.m_veterancyLevel);
	float const levelEnd = TowerVeterancy::GetExperienceForLevel(tower.m_veterancyLevel + 1);
	float const fraction = (tower.m_experience - levelStart) / (levelEnd - levelStart);
	float const experienceIntoLevel = std::floor(tower.m_experience - levelStart);
	ui.ProgressBar(bounds, fraction, StringUtils::StringF("%.0f/%.0f", experienceIntoLevel, levelEnd - levelStart), VETERANCY_BAR_TINT);
}



//----------------------------------------------------------------------------------------------------------------------
// The buttons only work on a pinned card, since that's the tower SInput sets the priority on. The key works on either.
//
static void AddTargetPriorityRow(SCUserInterface& userInterface, AABB2 row, CPlaceable const& placeable, bool isPinned,
	InspectionCardHover& out_hover)
{
	UIContext& ui = userInterface.m_ui;
	ui.Label(row, g_userSettings.m_keyBindings.AddKeyToText("Target", GameAction::CycleTargetPriority), Font::AlignLeftCenter);
	UILayout::CutTop(row, 3.f);
	UILayout::CutBottom(row, 3.f);

	// Cut from the right, so the last one goes first
	for (int priorityIndex = static_cast<int>(TargetPriority::Count) - 1; priorityIndex >= 0; --priorityIndex)
	{
		TargetPriority const priority = static_cast<TargetPriority>(priorityIndex);
		AABB2 const buttonBounds = UILayout::CutRight(row, TARGET_PRIORITY_BUTTON_WIDTH, TARGET_PRIORITY_BUTTON_GAP);
		UIButtonParams params;
		params.m_isEnabled = isPinned;
		params.m_isSolid = isPinned; // The hovered card lets the mouse through to the tower, or the card would flicker
		params.m_isSelected = placeable.m_targetPriority == priority;
		if (ui.Button(UIID("TargetPriority", priorityIndex), buttonBounds, TargetPriorityUtils::GetName(priority), params))
		{
			userInterface.m_requests.m_targetPriority = priority;
		}
		TrackHoveredRow(ui, buttonBounds, TargetPriorityUtils::GetDescription(priority), out_hover);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Its icon sits on the tower's base flavor
//
static void AddToppingRow(SCUserInterface& userInterface, AssetManager& assetManager, AABB2 const& bounds, ToppingDef const& toppingDef,
	FlavorDef const* baseFlavorDef, float textSize)
{
	UIContext& ui = userInterface.m_ui;

	AABB2 row = bounds;
	AABB2 const icon = UILayout::CutLeft(row, row.GetHeight(), 10.f);
	AddToppingIcon(userInterface, assetManager, icon, toppingDef, baseFlavorDef);
	ui.Label(row, toppingDef.m_displayName.ToString(), Font::AlignLeftCenter, textSize, ui.m_style.m_textTint);
}



//----------------------------------------------------------------------------------------------------------------------
// The base flavor is always first, it's added when the tower is placed, so it doesn't count as a swirl. Walls have no CTower
//
static int GetNumSwirls(CTower const* tower)
{
	if (!tower)
	{
		return 0;
	}
	return MathUtils::Max(tower->m_flavors.GetCount() - 1, 0);
}



//----------------------------------------------------------------------------------------------------------------------
static float GetTowerCardContentHeight(CPlaceable const& placeable, CTower const* tower, int numStats, bool showsTargetPriority)
{
	float contentHeight = INSPECTION_CARD_TITLE_HEIGHT + INSPECTION_CARD_SECTION_GAP + INSPECTION_CARD_ROW_HEIGHT * 2.f; // With the 2 rows about selling
	if (showsTargetPriority)
	{
		contentHeight += INSPECTION_CARD_ROW_HEIGHT;
	}
	if (placeable.m_isGhost)
	{
		contentHeight += INSPECTION_CARD_ROW_HEIGHT;
	}
	if (numStats > 0)
	{
		contentHeight += static_cast<float>(numStats) * INSPECTION_CARD_ROW_HEIGHT + INSPECTION_CARD_SECTION_GAP;
	}
	if (!tower)
	{
		return contentHeight;
	}

	contentHeight += INSPECTION_CARD_ROW_HEIGHT; // Exp bar
	int const numSwirls = GetNumSwirls(tower);
	if (numSwirls > 0)
	{
		contentHeight += static_cast<float>(numSwirls + 1) * SWIRL_ROW_HEIGHT;
	}
	int const numToppings = tower->m_toppings.GetCount();
	if (numToppings > 0)
	{
		contentHeight += static_cast<float>(numToppings + 1) * SWIRL_ROW_HEIGHT;
	}
	return contentHeight;
}



//----------------------------------------------------------------------------------------------------------------------
// Null for walls
//
static FlavorDef const* GetShownBaseFlavor(CPlaceable const& placeable, CTower const* tower)
{
	if (placeable.m_isFlavorHidden)
	{
		return FlavorDef::GetFlavorDef(Name("RandomFlavor"));
	}
	if (tower)
	{
		return tower->m_flavors.GetBase();
	}
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVeterancyRow(UIContext& ui, AABB2& card, CTower const& tower)
{
	AABB2 veterancyRow = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
	AABB2 const levelLabel = UILayout::CutRight(veterancyRow, VETERANCY_LEVEL_LABEL_WIDTH, INSPECTION_CARD_SECTION_GAP);
	ui.Label(levelLabel, StringUtils::StringF("Lv %i", tower.m_veterancyLevel), Font::AlignRightCenter, ui.m_style.m_textSize, VETERANCY_BAR_TINT);
	UILayout::CutTop(veterancyRow, 4.f);
	UILayout::CutBottom(veterancyRow, 4.f);
	AddVeterancyBar(ui, veterancyRow, tower);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddSwirlRows(SCUserInterface& userInterface, AssetManager& assetManager, AABB2& card, CTower const* tower, InspectionCardHover& hover)
{
	int const numSwirls = GetNumSwirls(tower);
	if (numSwirls == 0)
	{
		return;
	}

	UIContext& ui = userInterface.m_ui;
	ui.Label(UILayout::CutTop(card, SWIRL_ROW_HEIGHT), "Swirls", Font::AlignLeftCenter, SWIRL_TEXT_SIZE, ui.m_style.m_textTint);
	for (int swirlIndex = 0; swirlIndex < numSwirls; ++swirlIndex)
	{
		FlavorDef const& swirlFlavorDef = *tower->m_flavors.Get(swirlIndex + 1);
		AABB2 row = UILayout::CutTop(card, SWIRL_ROW_HEIGHT);
		UILayout::CutLeft(row, SWIRL_ROW_INDENT);
		AddFlavorRow(userInterface, assetManager, row, swirlFlavorDef, SWIRL_TEXT_SIZE);
		TrackHoveredRow(ui, row, swirlFlavorDef.m_desc, hover);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void AddToppingRows(SCUserInterface& userInterface, AssetManager& assetManager, AABB2& card, CTower const* tower, FlavorDef const* baseFlavorDef, InspectionCardHover& hover)
{
	if (!tower || tower->m_toppings.GetCount() == 0)
	{
		return;
	}

	UIContext& ui = userInterface.m_ui;
	ui.Label(UILayout::CutTop(card, SWIRL_ROW_HEIGHT), "Toppings", Font::AlignLeftCenter, SWIRL_TEXT_SIZE, ui.m_style.m_textTint);
	for (int toppingIndex = 0; toppingIndex < tower->m_toppings.GetCount(); ++toppingIndex)
	{
		ToppingDef const& toppingDef = *tower->m_toppings.Get(toppingIndex);
		AABB2 row = UILayout::CutTop(card, SWIRL_ROW_HEIGHT);
		UILayout::CutLeft(row, SWIRL_ROW_INDENT);
		AddToppingRow(userInterface, assetManager, row, toppingDef, baseFlavorDef, SWIRL_TEXT_SIZE);
		TrackHoveredRow(ui, row, toppingDef.m_desc, hover);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void AddSellRows(UIContext& ui, AABB2& card, RunData const& runData, CPlaceable const& placeable, bool canSellWithKey)
{
	int const numSellsLeft = MathUtils::Max(runData.GetIntAttribute(AttributeNames::SellLimit, 0) - runData.GetIntAttribute(AttributeNames::SellsUsed, 0), 0);
	Rgba8 const sellsLeftTint = numSellsLeft > 0 ? ui.m_style.m_textTint : ui.m_style.m_disabledTextTint;
	Rgba8 const refundTint = placeable.m_isGhost ? ui.m_style.m_textTint : sellsLeftTint; // Selling a ghost doesn't use one
	Rgba8 const sellTint = canSellWithKey ? refundTint : ui.m_style.m_disabledTextTint;
	AABB2 const sellRow = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
	ui.Label(sellRow, g_userSettings.m_keyBindings.AddKeyToText("Sell", GameAction::SellTower), Font::AlignLeftCenter, ui.m_style.m_textSize, sellTint);
	ui.Label(sellRow, StringUtils::StringF("+%s gold", AttributeUtils::FormatAttribute(AttributeNames::Gold, runData.GetSellRefund(placeable.m_costOfPurchase, placeable.m_isGhost)).c_str()), Font::AlignRightCenter, ui.m_style.m_textSize, sellTint);

	AABB2 const sellsLeftRow = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
	ui.Label(sellsLeftRow, "Sells Left", Font::AlignLeftCenter, ui.m_style.m_textSize, sellsLeftTint);
	ui.Label(sellsLeftRow, StringUtils::StringF("%i", numSellsLeft), Font::AlignRightCenter, ui.m_style.m_textSize, sellsLeftTint);
}



//----------------------------------------------------------------------------------------------------------------------
// Its base flavor as the title, its exp bar and level, then its swirls, stats, and what it sells for. SInput handles
// the Z key, which sells the tower under the mouse, so the sell rows are grey on a pinned tower the mouse isn't on.
//
static void AddTowerCard(SystemContext const& context, SCUserInterface& userInterface, AssetManager& assetManager, RunData const& runData, EntityID tower, bool isPinned, EntityID towerUnderCursor)
{
	CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(tower);
	CTags const* tags = context.GetComponentConst<CTags>(tower);
	CEntityName const* entityName = context.GetComponentConst<CEntityName>(tower);
	if (!placeable || !tags || !entityName || tags->HasTag(CommonNames::Obstacle))
	{
		return;
	}

	CTower const* towerComp = context.GetComponentConst<CTower>(tower); // Walls don't have either of these
	CAbility const* ability = context.GetComponentConst<CAbility>(tower);

	// A Random Flavor ghost hides what it rolled until it turns real, so no stats or target priority give it away either
	std::vector<TowerStat> stats;
	bool showsTargetPriority = false;
	if (ability && !placeable->m_isFlavorHidden)
	{
		GetTowerStats(stats, *ability);
		showsTargetPriority = ability->UsesTargetPriority();
	}

	UIContext& ui = userInterface.m_ui;
	float const contentHeight = GetTowerCardContentHeight(*placeable, towerComp, static_cast<int>(stats.size()), showsTargetPriority);
	AABB2 card = AddInspectionCardFrame(ui, contentHeight, isPinned);
	InspectionCardHover hover;

	AABB2 const titleRow = UILayout::CutTop(card, INSPECTION_CARD_TITLE_HEIGHT);
	FlavorDef const* baseFlavorDef = GetShownBaseFlavor(*placeable, towerComp);
	if (baseFlavorDef)
	{
		AddFlavorRow(userInterface, assetManager, titleRow, *baseFlavorDef, INSPECTION_CARD_TITLE_TEXT_SIZE);
		TrackHoveredRow(ui, titleRow, baseFlavorDef->m_desc, hover);
	}
	else
	{
		ui.Label(titleRow, entityName->m_defName.ToString(), Font::AlignLeftCenter, INSPECTION_CARD_TITLE_TEXT_SIZE, ui.m_style.m_textTint);
	}

	if (towerComp)
	{
		AddVeterancyRow(ui, card, *towerComp);
	}

	if (showsTargetPriority)
	{
		AddTargetPriorityRow(userInterface, UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT), *placeable, isPinned, hover);
	}

	if (placeable->m_isGhost)
	{
		bool const blocksPath = placeable->m_blockedPathVersion == context.GetSingletonConst<SCWorld>().m_pathSolidnessVersion;
		AABB2 const ghostRow = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
		ui.Label(ghostRow, "Ghost", Font::AlignLeftCenter);
		ui.Label(ghostRow, blocksPath ? "Would block path" : "Enemies in the way", Font::AlignRightCenter);
	}

	AddSwirlRows(userInterface, assetManager, card, towerComp, hover);
	AddToppingRows(userInterface, assetManager, card, towerComp, baseFlavorDef, hover);
	UILayout::CutTop(card, INSPECTION_CARD_SECTION_GAP);

	for (TowerStat const& stat : stats)
	{
		AABB2 const row = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
		ui.Label(row, stat.m_label, Font::AlignLeftCenter);
		ui.Label(row, stat.m_value, Font::AlignRightCenter);
		TrackHoveredRow(ui, row, stat.m_tooltip, hover);
	}
	if (!stats.empty())
	{
		UILayout::CutTop(card, INSPECTION_CARD_SECTION_GAP);
	}

	bool const canSellWithKey = tower == towerUnderCursor;
	AddSellRows(ui, card, runData, *placeable, canSellWithKey);
	AddHoveredRowTooltip(ui, hover);
}



//----------------------------------------------------------------------------------------------------------------------
// Adds nothing if it has none of that resistance
//
static void AddResistRow(UIContext& ui, AABB2& card, char const* label, float resist)
{
	if (resist <= 0.f)
	{
		return;
	}

	AABB2 const row = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
	ui.Label(row, label, Font::AlignLeftCenter);
	ui.Label(row, StringUtils::StringF("%.0f%%", resist * 100.f), Font::AlignRightCenter);
}



//----------------------------------------------------------------------------------------------------------------------
// Vulnerability always multiplies physical damage. Run modifiers can make it multiply burn and poison too
//
static std::string GetVulnerableTooltip(float damageMultiplier, DamageRuleFlags damageRuleFlags)
{
	bool const affectsBurn = (damageRuleFlags & DamageRule::VulnAffectsBurn) != 0;
	bool const affectsPoison = (damageRuleFlags & DamageRule::VulnAffectsPoison) != 0;

	char const* damageTypes = "Physical";
	if (affectsBurn && affectsPoison)
	{
		damageTypes = "Physical, burn and poison";
	}
	else if (affectsBurn)
	{
		damageTypes = "Physical and burn";
	}
	else if (affectsPoison)
	{
		damageTypes = "Physical and poison";
	}
	return StringUtils::StringF("%s damage taken is multiplied by %.2fx.", damageTypes, damageMultiplier);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVulnerableRow(SCUserInterface& userInterface, AssetManager& assetManager, AABB2 const& row, float damageMultiplier, DamageRuleFlags damageRuleFlags, InspectionCardHover& hover)
{
	UIContext& ui = userInterface.m_ui;
	AABB2 rowContents = row;
	AABB2 icon = UILayout::CutLeft(rowContents, rowContents.GetHeight(), ENEMY_STATUS_ICON_GAP);
	icon.Squeeze(ENEMY_STATUS_ICON_PADDING);
	AddIcon(userInterface, assetManager, icon, ICONS_SPRITE_SHEET, Name("Damage"), Rgba8::White); // Same icon as the vulnerability run modifiers
	ui.Label(rowContents, "Vulnerable", Font::AlignLeftCenter);
	ui.Label(rowContents, StringUtils::StringF("%.2fx", damageMultiplier), Font::AlignRightCenter);
	TrackHoveredRow(ui, row, GetVulnerableTooltip(damageMultiplier, damageRuleFlags), hover);
}



//----------------------------------------------------------------------------------------------------------------------
// Null for a normal enemy, which also leaves the tint as it was
//
static char const* GetRarityText(CEnemy const* enemy, Rgba8& titleTint)
{
	if (!enemy)
	{
		return nullptr;
	}

	switch (enemy->m_rarity)
	{
		case EnemyRarity::Boss:
		{
			titleTint = StaticGameSettings::s_rareEnemyOutlineTint;
			return "Boss";
		}
		case EnemyRarity::Rare:
		{
			titleTint = StaticGameSettings::s_rareEnemyOutlineTint;
			return "Rare";
		}
		case EnemyRarity::Magic:
		{
			titleTint = MAGIC_ENEMY_TEXT_TINT;
			return "Magic";
		}
		default:
			return nullptr;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static float GetEnemyCardContentHeight(CHealth const& health, int numStatusRows)
{
	int numRows = 1; // Health
	for (float const resist : { health.m_physicalResist, health.m_burnResist, health.m_poisonResist })
	{
		if (resist > 0.f)
		{
			++numRows;
		}
	}

	float contentHeight = INSPECTION_CARD_TITLE_HEIGHT + INSPECTION_CARD_SECTION_GAP + INSPECTION_CARD_ROW_HEIGHT * static_cast<float>(numRows);
	if (numStatusRows > 0)
	{
		contentHeight += INSPECTION_CARD_SECTION_GAP + INSPECTION_CARD_ROW_HEIGHT * static_cast<float>(numStatusRows);
	}
	return contentHeight;
}



//----------------------------------------------------------------------------------------------------------------------
static void AddHealthBarIconRows(SCUserInterface& userInterface, AssetManager& assetManager, AABB2& card, uint32_t iconMask, InspectionCardHover& hover)
{
	if (iconMask == 0)
	{
		return;
	}

	UIContext& ui = userInterface.m_ui;
	GridSpriteSheet const* iconSheet = GetSpriteSheet(userInterface, assetManager, HEALTH_BAR_ICONS_SPRITE_SHEET);
	for (int iconIndex = 0; iconIndex < s_healthBarIconCount; ++iconIndex)
	{
		if ((iconMask & (1u << iconIndex)) == 0)
		{
			continue;
		}

		HealthBarIconDef const& iconDef = HealthBarIconDef::GetIconDef(iconIndex);
		AABB2 const row = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
		AABB2 rowContents = row;
		AABB2 icon = UILayout::CutLeft(rowContents, rowContents.GetHeight(), ENEMY_STATUS_ICON_GAP);
		icon.Squeeze(ENEMY_STATUS_ICON_PADDING);
		if (iconSheet)
		{
			ui.Image(icon, *iconSheet, iconIndex, Rgba8::White); // Each icon's frame is its bit index
		}
		ui.Label(rowContents, iconDef.m_displayName, Font::AlignLeftCenter);
		TrackHoveredRow(ui, row, iconDef.m_desc, hover);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Its name and rarity, health, resistances, how vulnerable it is, and a row for each icon over its health bar right now,
// with what the icon means as the row's tooltip
//
static void AddEnemyCard(SystemContext const& context, SCUserInterface& userInterface, AssetManager& assetManager, RunData const& runData, EntityID enemy, bool isPinned)
{
	CHealth const* health = context.GetComponentConst<CHealth>(enemy);
	CEntityName const* entityName = context.GetComponentConst<CEntityName>(enemy);
	if (!health || !entityName)
	{
		return;
	}

	EntityDef const* entityDef = EntityDef::GetEntityDef(entityName->m_defName);
	std::string const displayName = entityDef ? entityDef->m_displayName : entityName->m_defName.ToString();

	UIContext& ui = userInterface.m_ui;
	CEnemy const* enemyComp = context.GetComponentConst<CEnemy>(enemy);
	Rgba8 titleTint = ui.m_style.m_textTint;
	char const* rarityText = GetRarityText(enemyComp, titleTint);

	uint32_t iconMask = health->m_affixIconMask;
	if (CTime const* time = context.GetComponentConst<CTime>(enemy))
	{
		iconMask = GetHealthBarIconMask(*health, *time);
	}

	bool const isVulnerable = health->m_physTakenMultiplier >= MIN_SHOWN_VULNERABILITY_MULTIPLIER;
	int numStatusRows = isVulnerable ? 1 : 0;
	for (uint32_t mask = iconMask; mask != 0; mask &= mask - 1)
	{
		++numStatusRows;
	}

	AABB2 card = AddInspectionCardFrame(ui, GetEnemyCardContentHeight(*health, numStatusRows), isPinned);
	InspectionCardHover hover;

	AABB2 const titleRow = UILayout::CutTop(card, INSPECTION_CARD_TITLE_HEIGHT, INSPECTION_CARD_SECTION_GAP);
	ui.Label(titleRow, displayName, Font::AlignLeftCenter, INSPECTION_CARD_TITLE_TEXT_SIZE, titleTint);
	if (rarityText)
	{
		ui.Label(titleRow, rarityText, Font::AlignRightCenter, ui.m_style.m_textSize, titleTint);
	}

	// Big boss numbers get smaller to fit beside the label instead of running into it
	AABB2 healthRow = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
	AABB2 const healthLabelBounds = UILayout::CutLeft(healthRow, ui.GetTextWidth("Health"), ui.m_style.m_textPadding);
	ui.Label(healthLabelBounds, "Health", Font::AlignLeftCenter);
	std::string const healthText = StringUtils::StringF("%.0f/%.0f", health->m_currentHealth, health->m_maxHealth);
	ui.FittedLabel(healthRow, healthText, Font::AlignRightCenter, 0.f, ui.m_style.m_textTint);

	AddResistRow(ui, card, "Physical Resist", health->m_physicalResist);
	AddResistRow(ui, card, "Burn Resist", health->m_burnResist);
	AddResistRow(ui, card, "Poison Resist", health->m_poisonResist);

	if (numStatusRows > 0)
	{
		UILayout::CutTop(card, INSPECTION_CARD_SECTION_GAP);
	}

	if (isVulnerable)
	{
		AABB2 const vulnerableRow = UILayout::CutTop(card, INSPECTION_CARD_ROW_HEIGHT);
		AddVulnerableRow(userInterface, assetManager, vulnerableRow, health->m_physTakenMultiplier, runData.m_damageRules.m_flags, hover);
	}

	AddHealthBarIconRows(userInterface, assetManager, card, iconMask, hover);
	AddHoveredRowTooltip(ui, hover);
}



//----------------------------------------------------------------------------------------------------------------------
// Bottom right, for the pinned tower or enemy, or else the one under the mouse
//
static void AddInspectionCard(SystemContext const& context, SCUserInterface& userInterface, AssetManager& assetManager, RunData const& runData, SCInputSystem const& scInput)
{
	bool const isPinned = scInput.m_pinnedEntity != EntityID::Invalid;
	EntityID const entity = isPinned ? scInput.m_pinnedEntity : scInput.m_inspectedEntity;
	if (entity == EntityID::Invalid || !context.IsValid(entity)) // May have been sold or died since SInput found it
	{
		return;
	}

	if (context.GetComponentConst<CPlaceable>(entity))
	{
		AddTowerCard(context, userInterface, assetManager, runData, entity, isPinned, scInput.m_towerUnderCursor);
	}
	else if (context.GetComponentConst<CHealth>(entity))
	{
		AddEnemyCard(context, userInterface, assetManager, runData, entity, isPinned);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Some have a second icon, which goes in the top right quarter. E.g. coffee with attack speed
//
static void AddModifierIcons(SCUserInterface& userInterface, AssetManager& assetManager, AABB2 const& bounds, RunModifierDef const& modifierDef)
{
	if (ToppingDef const* toppingDef = modifierDef.GetUnlockedTopping())
	{
		AddToppingIcon(userInterface, assetManager, bounds, *toppingDef, FlavorDef::GetFlavorDef(TOPPING_ICON_FLAVOR));
		return;
	}

	RunModifierDisplayData const& mainIcon = modifierDef.m_displayData;
	RunModifierDisplayData const& cornerIcon = modifierDef.m_secondaryDisplayData;
	AABB2 cornerIconBounds = AABB2(Vec2(0.f, 0.f), bounds.GetDimensions() * 0.5f);
	cornerIconBounds.SetCenter(bounds.maxs - bounds.GetDimensions() * 0.25f);
	AddIcon(userInterface, assetManager, bounds, mainIcon.m_spriteSheet, mainIcon.m_anim, mainIcon.m_tint);
	AddIcon(userInterface, assetManager, cornerIconBounds, cornerIcon.m_spriteSheet, cornerIcon.m_anim, cornerIcon.m_tint);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddModifierCard(SCUserInterface& userInterface, AssetManager& assetManager, Font const& font, RunData const& runData, int choiceIndex, AABB2 const& bounds)
{
	UIContext& ui = userInterface.m_ui;

	RunModifierDef const* modifierDef = runData.m_modifierChoices[choiceIndex];
	if (!modifierDef)
	{
		return;
	}

	// If it's already owned, choosing it levels it up, so describe that instead
	RunModifier const* ownedModifier = nullptr;
	for (RunModifier const* modifier : runData.m_activeRunModifiers)
	{
		if (modifier->m_def.m_name == modifierDef->m_name)
		{
			ownedModifier = modifier;
			break;
		}
	}

	std::string description;
	if (ownedModifier)
	{
		ownedModifier->GetDescription(description);
	}
	else
	{
		modifierDef->GetDescription(description);
	}

	// The whole card is a button, with everything else drawn on top of it
	if (ui.Button(UIID("ModifierCard", choiceIndex), bounds, ""))
	{
		userInterface.m_requests.m_modifierChoice = choiceIndex;
	}

	AABB2 contents = bounds;
	contents.Squeeze(20.f);
	ui.FittedLabel(UILayout::CutTop(contents, 60.f, 20.f), modifierDef->m_displayData.m_displayName);

	AABB2 const mainIconBounds = UILayout::Anchor(UILayout::CutTop(contents, 180.f, 30.f), Vec2(180.f, 180.f), Font::AlignCentered);
	AddModifierIcons(userInterface, assetManager, mainIconBounds, *modifierDef);

	ui.Label(UILayout::CutBottom(contents, 40.f, 10.f), g_userSettings.m_keyBindings.AddKeyToText("Select", KeyBindings::GetModifierChoiceAction(choiceIndex)), Font::AlignCentered);
	ui.Label(contents, font.WrapText(ui.m_style.m_textSize, contents.GetWidth(), description), Font::AlignTopCenter);
}



//----------------------------------------------------------------------------------------------------------------------
// Middle of the screen, over the rest of the HUD. SInput handles the 1, 2 and 3 keys
//
static void AddModifierCards(SCUserInterface& userInterface, AssetManager& assetManager, Font const& font, RunData const& runData)
{
	constexpr float cardWidth = 420.f;
	constexpr float cardHeight = 640.f;
	constexpr float cardGap = 20.f;
	constexpr float replaceButtonHeight = 50.f; // Reroll and Banish, side by side under each card
	constexpr float replaceButtonGap = 12.f;

	UIContext& ui = userInterface.m_ui;
	ui.Panel(ui.GetBounds(), Rgba8(0, 0, 0, 120));

	int const numCards = runData.m_numActiveModifierChoices;
	if (numCards == 0)
	{
		return; // SRunModifier picks them at the end of this frame
	}

	float const rowWidth = static_cast<float>(numCards) * (cardWidth + cardGap) - cardGap;
	AABB2 const row = UILayout::Anchor(ui.GetBounds(), Vec2(rowWidth, cardHeight + cardGap + replaceButtonHeight), Font::AlignCentered);
	std::array<AABB2, MAX_MODIFIER_CHOICES> replaceButtonRows;
	for (int choiceIndex = 0; choiceIndex < numCards && choiceIndex < MAX_MODIFIER_CHOICES; ++choiceIndex)
	{
		AABB2 column = UILayout::GetColumn(row, choiceIndex, numCards, cardGap);
		AABB2 const cardBounds = UILayout::CutTop(column, cardHeight, cardGap);
		AddModifierCard(userInterface, assetManager, font, runData, choiceIndex, cardBounds);
		replaceButtonRows[choiceIndex] = UILayout::Anchor(column, Vec2(cardWidth * 0.75f, replaceButtonHeight), Font::AlignTopCenter);
	}

	// After every card, so a tooltip isn't drawn under the card to its right
	std::string const rerollTooltip = StringUtils::StringF("Swap this card for a different modifier.\nRerolls left: %i", runData.GetRerollsLeft());
	std::string const banishTooltip = StringUtils::StringF("Swap this card for a different modifier, and never offer this one again this run.\nBanishes left: %i",
		runData.GetBanishesLeft());
	for (int choiceIndex = 0; choiceIndex < numCards && choiceIndex < MAX_MODIFIER_CHOICES; ++choiceIndex)
	{
		AABB2 const& buttonRow = replaceButtonRows[choiceIndex];

		AABB2 const rerollBounds = UILayout::GetColumn(buttonRow, 0, 2, replaceButtonGap);
		UIButtonParams rerollParams;
		rerollParams.m_isEnabled = runData.CanRerollModifierChoice(choiceIndex);
		if (ui.Button(UIID("ModifierReroll", choiceIndex), rerollBounds, "Reroll", rerollParams))
		{
			userInterface.m_requests.m_modifierReroll = choiceIndex;
		}

		AABB2 const banishBounds = UILayout::GetColumn(buttonRow, 1, 2, replaceButtonGap);
		UIButtonParams banishParams;
		banishParams.m_isEnabled = runData.CanBanishModifierChoice(choiceIndex);
		if (ui.Button(UIID("ModifierBanish", choiceIndex), banishBounds, "Banish", banishParams))
		{
			userInterface.m_requests.m_modifierBanish = choiceIndex;
		}
	}

	// After every button too, for the same reason
	for (int choiceIndex = 0; choiceIndex < numCards && choiceIndex < MAX_MODIFIER_CHOICES; ++choiceIndex)
	{
		AABB2 const& buttonRow = replaceButtonRows[choiceIndex];
		ui.Tooltip(UILayout::GetColumn(buttonRow, 0, 2, replaceButtonGap), rerollTooltip);
		ui.Tooltip(UILayout::GetColumn(buttonRow, 1, 2, replaceButtonGap), banishTooltip);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Top right. SInput handles the + and - keys
//
static void AddGameSpeed(UIContext& ui, RunData const& runData, UserInterfaceRequests& requests)
{
	constexpr float buttonSize = 50.f;

	AABB2 panel = UILayout::Anchor(ui.GetBounds(), Vec2(340.f, buttonSize + HUD_PADDING), Font::AlignTopRight);
	ui.Panel(panel);
	panel.Squeeze(HUD_PADDING * 0.5f);

	UIButtonParams slowDownParams;
	slowDownParams.m_isEnabled = runData.m_currentTimeDilation > StaticGameSettings::s_minTimeDilation;
	requests.m_slowDown = ui.Button("SlowDown", UILayout::CutLeft(panel, buttonSize), "-", slowDownParams);

	UIButtonParams speedUpParams;
	speedUpParams.m_isEnabled = runData.m_currentTimeDilation < StaticGameSettings::s_maxTimeDilation;
	requests.m_speedUp = ui.Button("SpeedUp", UILayout::CutRight(panel, buttonSize), "+", speedUpParams);

	ui.Label(panel, StringUtils::StringF("Speed: %.2fx", runData.m_currentTimeDilation), Font::AlignCentered);
}



//----------------------------------------------------------------------------------------------------------------------
// Bottom center, while there are modifiers to choose and any left to offer (not all maxed). SInput handles its key
//
static void AddModifierButton(UIContext& ui, RunData const& runData, float realTimeSeconds, UserInterfaceRequests& requests)
{
	int const numChoices = runData.GetIntAttribute(AttributeNames::ModifierChoices);
	if (numChoices <= 0)
	{
		return;
	}

	bool const hasRolledChoices = runData.m_numActiveModifierChoices > 0;
	if (!hasRolledChoices && !runData.HasModifiersToOffer())
	{
		return;
	}

	std::string text = "Hide Modifiers";
	Rgba8 const normalTextTint = ui.m_style.m_textTint;
	if (!runData.m_wantsModifierChoice)
	{
		text = numChoices == 1 ? "Choose a Modifier" : StringUtils::StringF("Choose %i Modifiers", numChoices);

		// Pulse, so it gets noticed
		float const opacity = MathUtils::RangeMap(MathUtils::SinDegrees(360.f * realTimeSeconds), -1.f, 1.f, 0.5f, 1.f);
		ui.m_style.m_textTint.a = static_cast<uint8_t>(opacity * 255.f);
	}

	text = g_userSettings.m_keyBindings.AddKeyToText(text, GameAction::ToggleModifiers);
	AABB2 const bounds = UILayout::Anchor(ui.GetBounds(), Vec2(420.f, 60.f), Font::AlignBottomCenter, HUD_PADDING * 0.5f);
	requests.m_toggleModifierChoice = ui.Button("ToggleModifierChoice", bounds, text);
	ui.m_style.m_textTint = normalTextTint;
}



//----------------------------------------------------------------------------------------------------------------------
// Top center, for a couple of seconds
//
static void AddMessage(UIContext& ui, Font const& font, SCRenderer const& scRenderer)
{
	constexpr float textSize = 40.f;
	constexpr float fadeSeconds = 0.5f;

	if (scRenderer.m_hudMessageSecondsRemaining <= 0.f)
	{
		return;
	}

	float const opacity = MathUtils::Min(scRenderer.m_hudMessageSecondsRemaining / fadeSeconds, 1.f);
	Rgba8 panelTint = ui.m_style.m_panelTint;
	panelTint.a = static_cast<uint8_t>(static_cast<float>(panelTint.a) * opacity);
	Rgba8 textTint = scRenderer.m_hudMessageTint;
	textTint.a = static_cast<uint8_t>(255.f * opacity);

	Vec2 const textDims = font.GetTextDims(textSize, ui.m_style.m_lineSpacing, scRenderer.m_hudMessage);
	AABB2 const panel = UILayout::Anchor(ui.GetBounds(), textDims + Vec2(HUD_PADDING, HUD_PADDING) * 2.f, Font::AlignTopCenter);
	ui.Panel(panel, panelTint);
	ui.Label(panel, scRenderer.m_hudMessage, Font::AlignCentered, textSize, textTint);
}



//----------------------------------------------------------------------------------------------------------------------
// Top center, below the message. Small, because the player can still look around and build while paused
//
static void AddPausedBanner(UIContext& ui)
{
	AABB2 area = ui.GetBounds();
	area.maxs.y -= 90.f;

	AABB2 panel = UILayout::Anchor(area, Vec2(500.f, 100.f), Font::AlignTopCenter);
	ui.Panel(panel);
	panel.Squeeze(10.f);
	ui.Label(UILayout::CutTop(panel, 45.f), "Paused", Font::AlignCentered, 45.f, ui.m_style.m_textTint);

	std::string const pauseKey = g_userSettings.m_keyBindings.GetKeyText(GameAction::Pause);
	std::string const advanceFrameKey = g_userSettings.m_keyBindings.GetKeyText(GameAction::AdvanceFrame);
	std::string text = pauseKey.empty() ? "" : pauseKey + " to resume";
	if (!advanceFrameKey.empty())
	{
		text += text.empty() ? "" : ", ";
		text += advanceFrameKey + " to advance a frame";
	}
	ui.FittedLabel(panel, text);
}



//----------------------------------------------------------------------------------------------------------------------
// Leaves out the name and level, because the row being hovered already shows them
//
static std::string GetModifierTooltip(RunModifier const& modifier)
{
	std::string text;
	modifier.GetCurrentDescription(text);

	while (!text.empty() && text.back() == '\n')
	{
		text.pop_back();
	}
	return text;
}



//----------------------------------------------------------------------------------------------------------------------
// Every modifier the player has, in the order they were picked. Fills each column before starting the next. The rows get
// shorter if there are too many to fit.
//
static void AddModifierList(SCUserInterface& userInterface, AssetManager& assetManager, Font const& font, RunData const& runData, AABB2 const& bounds, int numColumns)
{
	constexpr float columnGap = 15.f;

	UIContext& ui = userInterface.m_ui;
	ui.Panel(bounds);
	AABB2 contents = bounds;
	contents.Squeeze(MODIFIER_LIST_PADDING);
	ui.Label(UILayout::CutTop(contents, MODIFIER_LIST_TITLE_HEIGHT), "Modifiers", Font::AlignCentered, 40.f, Rgba8::AliceBlue);

	int const numModifiers = static_cast<int>(runData.m_activeRunModifiers.size());
	int const rowsPerColumn = MathUtils::Max((numModifiers + numColumns - 1) / numColumns, static_cast<int>(contents.GetHeight() / MODIFIER_ROW_HEIGHT));
	float const rowHeight = MathUtils::Min(MODIFIER_ROW_HEIGHT, contents.GetHeight() / static_cast<float>(rowsPerColumn));

	RunModifier const* hoveredModifier = nullptr;
	AABB2 hoveredRow;
	for (int modifierIndex = 0; modifierIndex < numModifiers; ++modifierIndex)
	{
		RunModifier const& modifier = *runData.m_activeRunModifiers[modifierIndex];
		AABB2 row = UILayout::GetColumn(contents, modifierIndex / rowsPerColumn, numColumns, columnGap);
		row.maxs.y -= static_cast<float>(modifierIndex % rowsPerColumn) * rowHeight;
		row.mins.y = row.maxs.y - rowHeight;
		bool const isHovered = row.IsPointInside(ui.GetMousePosition()); // Including the gap, so the tooltip doesn't flicker between rows
		row.mins.y += rowHeight * 0.1f;
		if (isHovered)
		{
			hoveredModifier = &modifier;
			hoveredRow = row;
		}
		ui.Panel(row, isHovered ? ui.m_style.m_buttonHoveredTint : ui.m_style.m_buttonTint);

		AABB2 rowContents = row;
		rowContents.Squeeze(rowHeight * 0.08f);
		AddModifierIcons(userInterface, assetManager, UILayout::CutLeft(rowContents, rowContents.GetHeight(), 10.f), modifier.m_def);

		float const textSize = rowHeight * 0.6f;
		if (modifier.m_def.m_maxLevel > 1)
		{
			std::string const levelText = StringUtils::StringF("%i/%i", modifier.m_level, modifier.m_def.m_maxLevel);
			AABB2 const levelBounds = UILayout::CutRight(rowContents, font.GetTextWidth(textSize, levelText) + 5.f, 10.f);
			ui.Label(levelBounds, levelText, Font::AlignLeftCenter, textSize, ui.m_style.m_textTint);
		}

		std::string const name = modifier.m_def.m_displayData.m_displayName;
		float const nameWidth = font.GetTextWidth(textSize, name);
		float const nameScale = nameWidth > rowContents.GetWidth() ? rowContents.GetWidth() / nameWidth : 1.f;
		ui.Label(rowContents, name, Font::AlignLeftCenter, textSize * nameScale, ui.m_style.m_textTint);
	}

	if (hoveredModifier) // After every row, so it's on top of them
	{
		ui.Tooltip(hoveredRow, GetModifierTooltip(*hoveredModifier));
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Middle of the screen, over everything else
//
static void AddPauseMenu(SCUserInterface& userInterface, AssetManager& assetManager, Font const& font, RunData const& runData)
{
	constexpr float buttonHeight = 70.f;
	constexpr float buttonGap = 20.f;

	UIContext& ui = userInterface.m_ui;
	UserInterfaceRequests& requests = userInterface.m_requests;
	ui.Panel(ui.GetBounds(), Rgba8(0, 0, 0, 120));

	if (userInterface.m_isSettingsOpen)
	{
		UserSettings settings = g_userSettings;
		SettingsMenuResult const result = SettingsMenu::Update(ui, userInterface.m_settingsMenu, settings);
		if (result.m_didChange)
		{
			userInterface.m_changedSettings = settings;
		}
		if (result.m_didClose)
		{
			userInterface.m_isSettingsOpen = false;
		}
		return;
	}

	constexpr float menuWidth = 500.f;
	constexpr float menuHeight = 530.f;

	// The modifiers go to the right of the buttons, with both together in the middle of the screen. Enough columns to keep the
	// list as short as the menu, or if there's no room for that many, the list gets taller.
	AABB2 column = UILayout::Anchor(ui.GetBounds(), Vec2(menuWidth, menuHeight), Font::AlignCentered);
	int const numModifiers = static_cast<int>(runData.m_activeRunModifiers.size());
	if (numModifiers > 0)
	{
		constexpr float listColumnWidth = 400.f;
		constexpr float listPaddings = MODIFIER_LIST_PADDING * 2.f + MODIFIER_LIST_TITLE_HEIGHT;
		AABB2 screen = ui.GetBounds();
		screen.Squeeze(HUD_PADDING);

		int const rowsPerColumn = static_cast<int>((menuHeight - listPaddings) / MODIFIER_ROW_HEIGHT);
		int const maxColumns = static_cast<int>((screen.GetWidth() - menuWidth - buttonGap) / listColumnWidth);
		int const numColumns = MathUtils::Clamp((numModifiers + rowsPerColumn - 1) / rowsPerColumn, 1, maxColumns);
		int const numRows = (numModifiers + numColumns - 1) / numColumns;

		float const listWidth = static_cast<float>(numColumns) * listColumnWidth;
		float const listHeight = MathUtils::Clamp(static_cast<float>(numRows) * MODIFIER_ROW_HEIGHT + listPaddings, menuHeight, screen.GetHeight());
		AABB2 area = UILayout::Anchor(screen, Vec2(menuWidth + buttonGap + listWidth, listHeight), Font::AlignCentered);
		column = UILayout::Anchor(UILayout::CutLeft(area, menuWidth, buttonGap), Vec2(menuWidth, menuHeight), Font::AlignCentered);
		AddModifierList(userInterface, assetManager, font, runData, area, numColumns);
	}
	ui.Panel(column);
	column.Squeeze(40.f);
	ui.Label(UILayout::CutTop(column, 80.f, 30.f), "Paused", Font::AlignCentered, 60.f, Rgba8::AliceBlue);

	UIButtonParams resumeParams;
	resumeParams.m_hotkey = g_userSettings.m_keyBindings.GetKey(GameAction::Pause);
	requests.m_resume = ui.Button("Resume", UILayout::CutTop(column, buttonHeight, buttonGap), g_userSettings.m_keyBindings.AddKeyToText("Resume", GameAction::Pause), resumeParams);

	if (ui.Button("OpenSettings", UILayout::CutTop(column, buttonHeight, buttonGap), "Settings"))
	{
		userInterface.m_isSettingsOpen = true;
		userInterface.m_settingsMenu = SettingsMenuState();
	}

	requests.m_save = ui.Button("Save", UILayout::CutTop(column, buttonHeight, buttonGap), "Save");

	// Escape opens this menu, leaves for the main menu from here, and quits from there. So pressing it three times always
	// gets to the desktop, with the game saved.
	UIButtonParams exitParams;
	exitParams.m_hotkey = static_cast<int>(KeyCode::Escape);
	requests.m_exitToMainMenu = ui.Button("ExitToMainMenu", UILayout::CutTop(column, buttonHeight, buttonGap), "Save and Exit to Menu (Esc)", exitParams);
}



//----------------------------------------------------------------------------------------------------------------------
// Middle of the screen, once the mission is won or lost
//
static void AddMissionResult(UIContext& ui, RunData const& runData, UserInterfaceRequests& requests)
{
	bool const isDefeat = runData.GetHealth() <= 0.f; // Even if the waves finished too, same as RunState::MissionOver
	ui.Panel(ui.GetBounds(), Rgba8(0, 0, 0, 120));

	AABB2 column = UILayout::Anchor(ui.GetBounds(), Vec2(500.f, 280.f), Font::AlignCentered);
	ui.Panel(column);
	column.Squeeze(40.f);
	ui.Label(UILayout::CutTop(column, 100.f, 30.f), isDefeat ? "Defeat" : "Victory", Font::AlignCentered, 90.f, isDefeat ? Rgba8::Red : Rgba8::Green);

	UIButtonParams params;
	params.m_hotkey = g_userSettings.m_keyBindings.GetKey(GameAction::Pause);
	std::string const text = g_userSettings.m_keyBindings.AddKeyToText(isDefeat ? "Main Menu" : "Continue", GameAction::Pause);
	requests.m_leaveFinishedMission = ui.Button("LeaveFinishedMission", column, text, params);
}



//----------------------------------------------------------------------------------------------------------------------
void SGameUI::Run(SystemContext const& context) const
{
	// Read Dependencies
	GameState const& gameState = *context.GetSingletonConst<SCGameState>().m_gameState;
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;
	SCWaves const& waves = context.GetSingletonConst<SCWaves>();
	SCWindow const& scWindow = context.GetSingletonConst<SCWindow>();

	// Write Dependencies
	AssetManager& assetManager = *context.GetSingleton<SCAssetManager>().GetAssetManager();
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	SCUserInterface& userInterface = context.GetSingleton<SCUserInterface>();
	UIContext& ui = userInterface.m_ui;

	scRenderer.m_hudMessageSecondsRemaining -= context.GetRealTimeDeltaSeconds();
	userInterface.m_requests = UserInterfaceRequests();

	Font const* font = scRenderer.GetRenderer()->GetDefaultFont();
	ui.BeginFrame(*scInput.GetInputSystem(), *scWindow.GetWindow(), font);
	if (font)
	{
		bool const isHudEnabled = scRenderer.m_isHudEnabled;
		bool const isPauseMenuOpen = userInterface.m_isPauseMenuOpen;
		bool const isGameOver = SInput::IsGameOver(waves, runData);
		bool const canPlay = !isPauseMenuOpen && !runData.m_wantsModifierChoice && !isGameOver;
		if (canPlay && gameState.IsPaused())
		{
			AddPausedBanner(ui);
		}
		if (isHudEnabled)
		{
			AddStats(ui, *font, runData, waves);
			if (!isPauseMenuOpen)
			{
				AddMessage(ui, *font, scRenderer);
			}

			ui.SetIsInteractive(canPlay); // The cards can cover it
			float const towerBarHeight = AddTowerBar(userInterface, assetManager, runData, scInput.m_towerPlacementIndex);
			AddToppingBar(userInterface, assetManager, runData, scInput.m_toppingIndex, towerBarHeight);
			if (canPlay)
			{
				AddInspectionCard(context, userInterface, assetManager, runData, scInput);
			}
		}

		ui.SetIsInteractive(!isPauseMenuOpen);
		if (runData.m_wantsModifierChoice) // Even without the HUD, because nothing else can be done until it's closed
		{
			AddModifierCards(userInterface, assetManager, *font, runData);
		}
		else if (isGameOver)
		{
			AddMissionResult(ui, runData, userInterface.m_requests);
		}
		if (isHudEnabled)
		{
			AddGameSpeed(ui, runData, userInterface.m_requests);
		}
		if (isHudEnabled || runData.m_wantsModifierChoice)
		{
			AddModifierButton(ui, runData, static_cast<float>(context.GetRealTimeSeconds()), userInterface.m_requests);
		}
		if (isPauseMenuOpen)
		{
			ui.SetIsInteractive(true);
			AddPauseMenu(userInterface, assetManager, *font, runData);
			AddMessage(ui, *font, scRenderer); // On top, to see whether saving worked
		}
	}
	ui.EndFrame();
}
