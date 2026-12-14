// Bradley Christensen - 2022-2026
#include "SCombatText.h"
#include "CHealth.h"
#include "CTransform.h"
#include "GameCommon.h"
#include "SCCamera.h"
#include "SCCombatText.h"
#include "SCFloatingText.h"
#include "UserSettings.h"
#include "WorldSettings.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/MathUtils.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// A total that's ready to be shown
//
struct CombatTextCandidate
{
	int		m_cellIndex = -1;
	int		m_typeIndex = -1;
	float	m_damage = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
static bool IsBiggerCandidate(CombatTextCandidate const& a, CombatTextCandidate const& b)
{
	return a.m_damage > b.m_damage;
}



//----------------------------------------------------------------------------------------------------------------------
static Rgba8 GetTint(CombatTextType type)
{
	switch (type)
	{
		case CombatTextType::Poison:	return Rgba8::Green;
		case CombatTextType::Burn:		return Rgba8::Orange;
		default:						return Rgba8::Crimson;
	}
}



//----------------------------------------------------------------------------------------------------------------------
// eg. 850, 1.2K, 3.4M
//
static std::string GetDamageString(float damage)
{
	// Compared to what would round up to 1000, so it's never "1000" or "1000.0K"
	if (damage < 999.5f)
	{
		return StringUtils::StringF("%.0f", damage);
	}

	constexpr char const* suffixes[] = { "K", "M", "B", "T" };
	constexpr int lastSuffixIndex = 3;

	int suffixIndex = 0;
	damage /= 1000.f;
	while (damage >= 999.95f && suffixIndex < lastSuffixIndex)
	{
		damage /= 1000.f;
		++suffixIndex;
	}
	return StringUtils::StringF("%.1f%s", damage, suffixes[suffixIndex]);
}



//----------------------------------------------------------------------------------------------------------------------
// Powers of 2, so it rarely changes while zooming
//
static float GetCellSize(float cameraHeight)
{
	float cellSize = StaticWorldSettings::s_tileWidth;
	while (cellSize < cameraHeight * StaticGameSettings::s_combatTextMinCellSize)
	{
		cellSize *= 2.f;
	}
	return cellSize;
}



//----------------------------------------------------------------------------------------------------------------------
static void AddDamageThisFrame(SystemContext const& context, SCCombatText& combatText, AABB2 const& cameraBounds)
{
	auto& healthStorage = context.GetArrayStorageConst<CHealth>();
	auto& transformStorage = context.GetArrayStorageConst<CTransform>();

	for (auto it = context.Iterate<CHealth, CTransform>(); it.IsValid(); ++it)
	{
		CHealth const& health = healthStorage[it];
		if (health.m_physicalThisFrame <= 0.f && health.m_poisonThisFrame <= 0.f && health.m_burnThisFrame <= 0.f)
		{
			continue;
		}

		Vec2 const& pos = transformStorage[it].m_pos;
		if (!cameraBounds.IsPointInside(pos))
		{
			continue;
		}

		combatText.AddDamage(CombatTextType::Physical, pos, health.m_physicalThisFrame);
		combatText.AddDamage(CombatTextType::Poison, pos, health.m_poisonThisFrame);
		combatText.AddDamage(CombatTextType::Burn, pos, health.m_burnThisFrame);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Returns false if the cell has nothing left to show
//
static bool UpdateCell(CombatTextCell& cell, float deltaSeconds)
{
	bool isInUse = false;
	for (CombatTextTotal& total : cell.m_totals)
	{
		total.m_secondsUntilReady = MathUtils::Max(total.m_secondsUntilReady - deltaSeconds, 0.f);
		total.m_secondsSinceDamage += deltaSeconds;
		if (total.m_secondsSinceDamage > StaticGameSettings::s_combatTextForgetSeconds)
		{
			total.m_damage = 0.f;
			total.m_posTimesDamage = Vec2(0.f, 0.f);
		}
		isInUse |= total.m_damage > 0.f || total.m_secondsUntilReady > 0.f;
	}
	return isInUse;
}



//----------------------------------------------------------------------------------------------------------------------
static void ShowTotal(CombatTextTotal& total, CombatTextType type, SCCombatText& combatText, float cameraHeight, std::vector<FloatingTextInstance>& out_instances)
{
	combatText.m_biggestRecentDamage = MathUtils::Max(combatText.m_biggestRecentDamage, total.m_damage);
	float const relativeDamage = std::sqrt(total.m_damage / combatText.m_biggestRecentDamage);
	float const sizeMultiplier = MathUtils::InterpolateClamped(1.f, StaticGameSettings::s_combatTextMaxSizeMultiplier, relativeDamage);

	// Above what was hit, hits highest
	float const row = static_cast<float>(static_cast<int>(CombatTextType::Count) - static_cast<int>(type));

	FloatingTextInstance& instance = out_instances.emplace_back();
	instance.m_text = GetDamageString(total.m_damage);
	instance.m_pos = total.m_posTimesDamage / total.m_damage + Vec2(0.f, row * StaticGameSettings::s_combatTextRowHeight * cameraHeight);
	instance.m_velocity = Vec2(0.f, StaticGameSettings::s_combatTextRiseSpeed * cameraHeight);
	instance.m_scale = StaticGameSettings::s_combatTextHeight * cameraHeight * sizeMultiplier;
	instance.m_lifetimeSeconds = StaticGameSettings::s_combatTextLifetime;
	instance.m_fadeOutSeconds = StaticGameSettings::s_combatTextFadeOutSeconds;
	instance.m_hasOutline = true;
	instance.m_tint = GetTint(type);

	total.m_damage = 0.f;
	total.m_posTimesDamage = Vec2(0.f, 0.f);
	total.m_secondsUntilReady = StaticGameSettings::s_combatTextInterval;
}



//----------------------------------------------------------------------------------------------------------------------
void SCombatText::Startup()
{
	AddReadDependencies<CHealth, CTransform, SCCamera>();
	AddWriteDependencies<SCCombatText, SCFloatingText>();

	m_runWhilePaused = false;
}



//----------------------------------------------------------------------------------------------------------------------
void SCombatText::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();

	// Write Dependencies
	SCCombatText& combatText = context.GetSingleton<SCCombatText>();
	SCFloatingText& floatingText = context.GetSingleton<SCFloatingText>();

	if (!g_userSettings.m_isCombatTextOn)
	{
		combatText.Clear();
		floatingText.m_combatTextInstances.clear();
		return;
	}

	if (context.m_deltaSeconds <= 0.f)
	{
		return; // The damage from the last frame that time moved is still there, and was already added
	}

	AABB2 const cameraBounds = camera.m_worldCamera.GetTranslatedOrthoBounds2D();
	float const cameraHeight = cameraBounds.GetHeight();
	float const realDeltaSeconds = context.GetRealTimeDeltaSeconds(); // So there aren't more numbers when the game is sped up

	combatText.SetCellSize(GetCellSize(cameraHeight));
	combatText.m_biggestRecentDamage *= std::exp(-realDeltaSeconds);
	AddDamageThisFrame(context, combatText, cameraBounds.GetExpandedBy(StaticGameSettings::s_combatTextCameraMargin));

	for (int cellIndex = static_cast<int>(combatText.m_cells.size()) - 1; cellIndex >= 0; --cellIndex)
	{
		if (!UpdateCell(combatText.m_cells[cellIndex], realDeltaSeconds))
		{
			combatText.RemoveCell(cellIndex);
		}
	}

	std::vector<CombatTextCandidate> candidates;
	for (int cellIndex = 0; cellIndex < static_cast<int>(combatText.m_cells.size()); ++cellIndex)
	{
		for (int typeIndex = 0; typeIndex < static_cast<int>(CombatTextType::Count); ++typeIndex)
		{
			CombatTextTotal const& total = combatText.m_cells[cellIndex].m_totals[typeIndex];
			if (total.m_damage >= 1.f && total.m_secondsUntilReady <= 0.f)
			{
				candidates.push_back({ cellIndex, typeIndex, total.m_damage });
			}
		}
	}

	// Biggest first. Any that don't fit keep adding up, and try again next frame
	std::sort(candidates.begin(), candidates.end(), IsBiggerCandidate);
	for (CombatTextCandidate const& candidate : candidates)
	{
		if (static_cast<int>(floatingText.m_combatTextInstances.size()) >= StaticGameSettings::s_maxCombatTexts)
		{
			break;
		}

		CombatTextTotal& total = combatText.m_cells[candidate.m_cellIndex].m_totals[candidate.m_typeIndex];
		ShowTotal(total, static_cast<CombatTextType>(candidate.m_typeIndex), combatText, cameraHeight, floatingText.m_combatTextInstances);
	}
}
