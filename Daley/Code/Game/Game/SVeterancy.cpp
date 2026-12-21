// Bradley Christensen - 2022-2026
#include "SVeterancy.h"
#include "CTower.h"
#include "CTransform.h"
#include "SCFloatingText.h"
#include "SCInputSystem.h"
#include "SCVeterancy.h"
#include "TowerVeterancy.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
static void AddLevelUpText(SCFloatingText& scFloatingText, Vec2 const& pos, int newLevel)
{
	FloatingTextInstance floatingTextInstance;
	floatingTextInstance.m_pos = pos;
	floatingTextInstance.m_lifetimeSeconds = 2.f;
	floatingTextInstance.m_velocity = Vec2(0.f, 1.f);
	floatingTextInstance.m_scale = 1.f;
	floatingTextInstance.m_tint = Rgba8::Gold;
	floatingTextInstance.m_hasOutline = true;

	if (TowerVeterancy::IsMaxLevel(newLevel))
	{
		floatingTextInstance.m_text = "Max level!";
	}
	else
	{
		floatingTextInstance.m_text = StringUtils::StringF("Level %i!", newLevel);
	}

	scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
}



//----------------------------------------------------------------------------------------------------------------------
void SVeterancy::Startup()
{
	AddReadDependencies<CTransform>();
	AddWriteDependencies<SCVeterancy, CTower, SCFloatingText>();

	m_runWhilePaused = true; // So TowerExp works from the console while paused

	DevConsoleUtils::AddDevConsoleCommand("TowerExp", SVeterancy::AddTowerExperience, "amount", DevConsoleArgType::Float);
}



//----------------------------------------------------------------------------------------------------------------------
void SVeterancy::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto const& transformStorage = context.GetArrayStorageConst<CTransform>();

	// Write Dependencies
	SCVeterancy& scVeterancy = context.GetSingleton<SCVeterancy>();
	SCFloatingText& scFloatingText = context.GetSingleton<SCFloatingText>();
	auto& towerStorage = context.GetArrayStorage<CTower>();

	for (ExperienceGrant const& grant : scVeterancy.m_pendingGrants)
	{
		// Only towers level up (enemies and walls can be pinned for TowerExp too)
		if (!context.IsValid(grant.m_tower) || !context.HasComponent<CTower>(grant.m_tower))
		{
			continue;
		}

		CTower& tower = towerStorage[grant.m_tower];
		if (TowerVeterancy::IsMaxLevel(tower.m_veterancyLevel))
		{
			continue;
		}

		tower.m_experience += grant.m_experience;

		int newLevel = TowerVeterancy::GetLevelForExperience(tower.m_experience);
		if (newLevel > tower.m_veterancyLevel)
		{
			tower.m_veterancyLevel = newLevel;
			if (TowerVeterancy::IsMaxLevel(newLevel))
			{
				tower.m_experience = TowerVeterancy::GetExperienceForLevel(newLevel);
			}

			if (context.HasComponent<CTransform>(grant.m_tower))
			{
				CTransform const& transform = transformStorage[grant.m_tower];
				AddLevelUpText(scFloatingText, transform.m_pos, newLevel);
			}
		}
	}

	scVeterancy.m_pendingGrants.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void SVeterancy::Shutdown() const
{
	DevConsoleUtils::RemoveDevConsoleCommand("TowerExp", SVeterancy::AddTowerExperience);
}



//----------------------------------------------------------------------------------------------------------------------
// Gives the pinned tower (or the one under the mouse) exp, for testing swirls without playing for ages
//
bool SVeterancy::AddTowerExperience(NamedProperties& args)
{
	SCInputSystem const& scInput = g_ecs->GetSingleton<SCInputSystem>();
	EntityID tower = scInput.m_pinnedEntity;
	if (tower == EntityID::Invalid)
	{
		tower = scInput.m_towerUnderCursor;
	}

	if (tower == EntityID::Invalid)
	{
		DevConsoleUtils::LogError("TowerExp - pin a tower first");
		return false;
	}

	SCVeterancy& scVeterancy = g_ecs->GetSingleton<SCVeterancy>();
	scVeterancy.AddExperience(tower, args.Get<float>("amount", 0.f));
	return true;
}
