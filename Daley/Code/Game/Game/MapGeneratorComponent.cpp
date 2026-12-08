// Bradley Christensen - 2022-2026
#include "MapGeneratorComponent.h"
#include "BiomeDef.h"
#include "EntityDef.h"
#include "MapGenerator.h"
#include "MapGeneratorComponentDef.h"
#include "SCWorld.h"
#include "SInput.h" // todo: Weird include for function, move it later
#include "TileDef.h"
#include "TileSelectorComponent.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Noise.h"
#include "Engine/Performance/ScopedTimer.h"



//----------------------------------------------------------------------------------------------------------------------
TileGeneratorComponent::TileGeneratorComponent(TileGeneratorComponentDef const& def) : m_tileSelectorName(def.m_tileSelectorName), m_tileName(def.m_tileName)
{
	m_runOrder = def.m_runOrder;
}



//----------------------------------------------------------------------------------------------------------------------
bool TileGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("TileGeneratorComponent::Generate");

	TileDef const* tileDef = TileDef::GetTileDef(m_tileName);
	if (!tileDef)
	{
		ERROR_AND_DIE(StringUtils::StringF("TileDef not found for tile: %s", m_tileName.ToCStr()));
	}

	Tile defaultTile = tileDef->GetDefaultTile(m_tileName);

	TileSelectorComponent* selector = generator.GetTileSelectorComponentByName(m_tileSelectorName);
	if (!selector)
	{
		ERROR_AND_DIE(StringUtils::StringF("TileSelectorComponent not found: %s", m_tileSelectorName.ToCStr()));
	}

	selector->ForEachSelectedTile(generator, world, [&](IntVec2 const& tileCoords)
	{
		world.SetTile(tileCoords, defaultTile);
		return true; // Continue iterating
	});

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
EntityGeneratorComponent::EntityGeneratorComponent(EntityGeneratorComponentDef const& def) : m_tileSelectorName(def.m_tileSelectorName), m_entityName(def.m_entityName)
{
	m_runOrder = def.m_runOrder;
}



//----------------------------------------------------------------------------------------------------------------------
bool EntityGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("EntityGeneratorComponent::Generate");

	EntityDef const* entityDef = EntityDef::GetEntityDef(m_entityName);
	if (!entityDef)
	{
		ERROR_AND_DIE(StringUtils::StringF("EntityDef not found for entity: %s", m_entityName.ToCStr()));
	}

	TileSelectorComponent* selector = generator.GetTileSelectorComponentByName(m_tileSelectorName);
	if (!selector)
	{
		ERROR_AND_DIE(StringUtils::StringF("TileSelectorComponent not found: %s", m_tileSelectorName.ToCStr()));
	}


	selector->ForEachSelectedTile(generator, world, [&](IntVec2 const& tileCoords)
	{
		TowerPlacementRequest placementInfo = SInput::MakeTowerPlacementRequest(m_entityName, Name::Invalid, world.GetTileCenter(tileCoords), world, true);

		world.m_generatedTowers.push_back(placementInfo);
		return true; // Continue iterating
	});

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
DiscGoalGeneratorComponent::DiscGoalGeneratorComponent(DiscGoalGeneratorComponentDef const& def) : m_alignment(def.m_alignment), m_radius(def.m_radius)
{
	m_runOrder = def.m_runOrder;
}



//----------------------------------------------------------------------------------------------------------------------
bool DiscGoalGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("DiscGoalGeneratorComponent::Generate");

	float goalCenterX = StaticWorldSettings::s_visibleWorldMinsX + (StaticWorldSettings::s_visibleWorldWidth * m_alignment.x);
	float goalCenterY = StaticWorldSettings::s_visibleWorldMinsY + (StaticWorldSettings::s_visibleWorldHeight * m_alignment.y);

	float goalRadius = m_radius;
	goalRadius *= 0.99f;

	Vec2 goalCenter = Vec2(goalCenterX, goalCenterY);

	BiomeDef const* biomeDef = generator.GetBiomeDef();
	Name tileName = biomeDef->m_goalTile;

	// Set goal tiles after path tiles, so they take precedence if they overlap
	Tile goalTile = TileDef::GetDefaultTile(tileName);
	goalTile.SetIsGoal(true);
	goalTile.SetIsPath(true);

	world.ForEachPlayableTileOverlappingCircle(goalCenter, goalRadius, [&world, &goalTile](IntVec2 const& tileCoords)
	{
		world.SetTile(tileCoords, goalTile);
		return true;
	});

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
RectGoalGeneratorComponent::RectGoalGeneratorComponent(RectGoalGeneratorComponentDef const& def) : m_alignment(def.m_alignment), m_dims(def.m_dims)
{
	m_runOrder = def.m_runOrder;
}



//----------------------------------------------------------------------------------------------------------------------
bool RectGoalGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("RectGoalGeneratorComponent::Generate");

	float goalCenterX = StaticWorldSettings::s_visibleWorldMinsX + (StaticWorldSettings::s_visibleWorldWidth * m_alignment.x);
	float goalCenterY = StaticWorldSettings::s_visibleWorldMinsY + (StaticWorldSettings::s_visibleWorldHeight * m_alignment.y);

	Vec2 goalCenter = Vec2(goalCenterX, goalCenterY);
	AABB2 goalBounds = AABB2(goalCenter, (float) m_dims.x * 0.5f, (float) m_dims.y * 0.5f);
	goalBounds.Squeeze(0.01f); // Make sure we don't count tiles past the end of the AABB if it lines up perfectly with tile edges

	BiomeDef const* biomeDef = generator.GetBiomeDef();
	Name tileName = biomeDef->m_goalTile;

	// Set goal tiles after path tiles, so they take precedence if they overlap
	Tile goalTile = TileDef::GetDefaultTile(tileName);
	goalTile.SetIsGoal(true);
	goalTile.SetIsPath(true);

	world.ForEachPlayableTileOverlappingAABB(goalBounds, [&world, &goalTile](IntVec2 const& tileCoords)
	{
		world.SetTile(tileCoords, goalTile);
		return true;
	});

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
PerlinWormPathGeneratorComponent::PerlinWormPathGeneratorComponent(PerlinWormPathGeneratorComponentDef const& def)
{
	m_startPos = def.m_startPos;
	m_startDir = def.m_startDir.GetNormalized();
	m_thicknessRange = def.m_thicknessRange;
	m_thicknessNoiseScale = def.m_thicknessNoiseScale;
	m_thicknessGrowth = def.m_thicknessGrowth;
	m_splitChance = def.m_splitChance;
	m_splitAngleDeg = def.m_splitAngleDeg;
	m_maxSplits = def.m_maxSplits;
	m_seedOffset = def.m_seedOffset;
	m_runOrder = def.m_runOrder;
}



//----------------------------------------------------------------------------------------------------------------------
bool PerlinWormPathGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("PerlinWormPathGeneratorComponent::Generate");

	struct PerlinWorm
	{
		Vec2 m_pos;
		Vec2 m_dir;
		IntVec2 m_tileCoords;
		float m_grownRadius = 0.f; // Radius gained so far from m_thicknessGrowth. Splits inherit it.
	};

	uint32_t seed = generator.GetSeed() + m_seedOffset;

	float startX = StaticWorldSettings::s_visibleWorldMinsX + (StaticWorldSettings::s_visibleWorldWidth * m_startPos.x);
	float startY = StaticWorldSettings::s_visibleWorldMinsY + (StaticWorldSettings::s_visibleWorldHeight * m_startPos.y);
	Vec2 startPos = Vec2(startX, startY);

	BiomeDef const* biomeDef = generator.GetBiomeDef();
	Tile pathTile = TileDef::GetDefaultTile(biomeDef->m_pathTile);
	pathTile.SetIsPath(true);

	std::vector<PerlinWorm> worms;
	worms.emplace_back(PerlinWorm{ startPos, m_startDir, world.GetTileCoordsAtWorldPos(startPos) });

	float numWormsProcessed = 0.f;
	int numSplits = 0;

	int splitNoiseLocation = 0;

	while (!worms.empty())
	{
		PerlinWorm worm = worms.front();
		worms.erase(worms.begin());

		numWormsProcessed += 1.f;
		uint32_t wormSeed = seed + static_cast<uint32_t>(numWormsProcessed);

		int maxIterations = 100'000;
		int iterationCount = 0;
		float noiseLocation = 0.f;

		while (world.m_tiles.IsValidCoords(worm.m_tileCoords))
		{
			iterationCount++;
			if (iterationCount > maxIterations)
			{
				DevConsoleUtils::LogError("PerlinWormPathGeneratorComponent::Generate - Reached max iterations while generating paths.");
				break;
			}

			noiseLocation += 0.04f;
			float noiseValue = Noise::GetPerlinNoise1D(noiseLocation, 1.f, 5, 0.5f, 2.f, true, wormSeed);
			Vec2 wormDir = worm.m_dir.GetRotated(noiseValue * 45.f); // todo: parameterize
			Vec2 nextWormLocation = worm.m_pos + wormDir;
			IntVec2 wormCoords = world.GetTileCoordsAtWorldPos(worm.m_pos);

			if (!world.IsTileVisible(wormCoords))
			{
				if (wormCoords.x < StaticWorldSettings::s_visibleWorldBeginIndexX)
				{
					wormDir = Vec2(-1.f, 0.f);
				}
				if (wormCoords.x > StaticWorldSettings::s_visibleWorldEndIndexX)
				{
					wormDir = Vec2(1.f, 0.f);
				}
				if (wormCoords.y < StaticWorldSettings::s_visibleWorldBeginIndexY)
				{
					wormDir = Vec2(0.f, -1.f);
				}
				if (wormCoords.y > StaticWorldSettings::s_visibleWorldEndIndexY)
				{
					wormDir = Vec2(0.f, 1.f);
				}
				nextWormLocation = worm.m_pos + wormDir;
			}

			bool canSplit = numSplits < m_maxSplits;
			if (canSplit)
			{
				float splitNoise = Noise::GetNoiseZeroToOne1D(splitNoiseLocation, seed + iterationCount);
				splitNoiseLocation++;

				bool didSplit = splitNoise < m_splitChance;
				if (didSplit)
				{
					numSplits++;
					PerlinWorm splitWorm = worm;
					float splitRotation = iterationCount % 2 == 0 ? m_splitAngleDeg : -m_splitAngleDeg;
					splitWorm.m_dir = worm.m_dir.GetRotated(splitRotation);
					worms.push_back(splitWorm);
				}
			}

			float capsuleRadius = m_thicknessRange.x;
			float capsuleVariance = m_thicknessRange.y - m_thicknessRange.x;
			float capsuleRadiusNoise = Noise::GetPerlinNoise1D_01(noiseLocation, m_thicknessNoiseScale, 2, 0.5f, true, wormSeed);
			capsuleRadius += capsuleVariance * capsuleRadiusNoise;
			capsuleRadius *= 0.5f;

			// Each capsule is a little bigger than the last
			capsuleRadius += worm.m_grownRadius;
			worm.m_grownRadius += 0.5f * m_thicknessGrowth * (nextWormLocation - worm.m_pos).GetLength(); // Thickness is a diameter
			capsuleRadius = MathUtils::Max(capsuleRadius, 1.f); // minimum radius of 1

			world.ForEachPlayableTileOverlappingCapsule(worm.m_pos, nextWormLocation, capsuleRadius, [&world, &pathTile](IntVec2 const& tileCoords)
			{
				if (world.IsTileInGoal(tileCoords))
				{
					return true; // Don't overwrite goal tiles
				}
				world.SetTile(tileCoords, pathTile);
				return true;
			});

			worm.m_pos = nextWormLocation;
			worm.m_tileCoords = world.GetTileCoordsAtWorldPos(worm.m_pos);
		}
	}

	return true;
}