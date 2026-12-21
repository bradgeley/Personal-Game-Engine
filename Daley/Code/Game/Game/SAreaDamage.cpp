// Bradley Christensen - 2022-2026
#include "SAreaDamage.h"
#include "CHealth.h"
#include "CTime.h"
#include "SCAreaDamage.h"
#include "SCCollision.h"
#include "SCRunData.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
void SAreaDamage::Startup()
{
	AddReadDependencies<SCCollision, SCRunData>();
	AddWriteDependencies<SCAreaDamage, CHealth, CTime>();

	m_runWhilePaused = false;
}



//----------------------------------------------------------------------------------------------------------------------
void SAreaDamage::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCCollision const& scCollision = context.GetSingletonConst<SCCollision>();
	DamageRules const& damageRules = context.GetSingletonConst<SCRunData>().GetDamageRules();

	// Write Dependencies
	auto& areaDamage = context.GetSingleton<SCAreaDamage>();
	auto& healthStorage = context.GetArrayStorage<CHealth>();
	auto& timeStorage = context.GetArrayStorage<CTime>();

	// Each enemy in a tile any area hit overlapped takes that tile's summed payload once. Every enemy in the tile is
	// hit, even one just outside the area, so there's no per-enemy distance check.
	for (AreaTileDamage const& tileDamage : areaDamage.m_tileDamage)
	{
		scCollision.ForEachEnemyInTile(tileDamage.m_tileIndex, [&](EntityID entityID)
		{
			if (!context.IsValid(entityID))
			{
				return true;
			}

			CHealth& health = healthStorage[entityID];
			if (health.GetHealthReachedZero())
			{
				return true;
			}

			for (int slot = 0; slot < AreaTileDamage::NUM_SLOTS; ++slot)
			{
				if ((tileDamage.m_usedSlots & (1 << slot)) == 0)
				{
					continue;
				}

				HitPayload const& payload = tileDamage.m_payloads[slot];
				if (payload.IsRelevantToHealth())
				{
					health.TakePayload(payload, damageRules);
				}
				if (payload.IsRelevantToTime())
				{
					timeStorage[entityID].TakePayload(payload);
				}
			}
			return true;
		});
	}

	areaDamage.Clear();
}
