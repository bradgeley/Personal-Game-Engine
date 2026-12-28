// Bradley Christensen - 2022-2026
#include "SLighting.h"
#include "SCWorld.h"
#include "SCLighting.h"
#include "SCRenderer.h"
#include "TileDef.h"
#include "WorldSettings.h"
#include "WorldShaderCPU.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/ConstantBuffer.h"
#include "Engine/Renderer/Renderer.h"



//----------------------------------------------------------------------------------------------------------------------
void SLighting::Startup()
{
	AddWriteDependencies<SCWorld, SCLighting, SCRenderer>();

    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    scRenderer.m_lightingConstantsBuffer = renderer.MakeConstantBuffer(sizeof(LightingConstants));

	DevConsoleUtils::AddDevConsoleCommand("ToggleLighting", &SLighting::ToggleLighting);

	SCWorld& scWorld = g_ecs->GetSingleton<SCWorld>();
    scWorld.ForEachVisibleTile([&scWorld](IntVec2 const& tileCoords, int)
    {
        Tile& tile = scWorld.m_tiles.GetRef(tileCoords);
        tile.SetLightingDirty(true);
        return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
void SLighting::Shutdown() const
{
    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();
    renderer.ReleaseConstantBuffer(scRenderer.m_lightingConstantsBuffer);

    DevConsoleUtils::RemoveDevConsoleCommand("ToggleLighting", &SLighting::ToggleLighting);
}



//----------------------------------------------------------------------------------------------------------------------
static IntVec2 const s_neighborOffsets[4] = { IntVec2(1, 0), IntVec2(-1, 0), IntVec2(0, 1), IntVec2(0, -1) };



//----------------------------------------------------------------------------------------------------------------------
// The brighter of the tile's own light and its brightest neighbor - 1
//
static void GetCorrectLighting(SCWorld const& scWorld, IntVec2 const& tileCoords, Tile const& tile, uint8_t& out_indoor, uint8_t& out_outdoor)
{
    TileDef const& tileDef = *TileDef::GetTileDef(tile.m_id);
    out_indoor = tileDef.m_indoorLight;
    out_outdoor = tile.IsSolid() ? 0 : StaticWorldSettings::s_maxOutdoorLighting; // All tiles that are not Solid get full outdoor light (for now)

    for (IntVec2 const& neighborOffset : s_neighborOffsets)
    {
        IntVec2 neighborCoords = tileCoords + neighborOffset;
        if (!scWorld.IsTileVisible(neighborCoords))
        {
            continue;
        }
        Tile const& neighborTile = scWorld.m_tiles.GetRef(neighborCoords);
        uint8_t neighborOutdoorLight = neighborTile.GetOutdoorLighting();
        if (neighborOutdoorLight > out_outdoor + 1)
        {
            out_outdoor = neighborOutdoorLight - 1;
        }
        uint8_t neighborIndoorLight = neighborTile.GetIndoorLighting();
        if (neighborIndoorLight > out_indoor + 1)
        {
            out_indoor = neighborIndoorLight - 1;
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
static void QueueNeighbors(SCWorld& scWorld, IntVec2 const& tileCoords, std::vector<int>& dirtyQueue)
{
    for (IntVec2 const& neighborOffset : s_neighborOffsets)
    {
        IntVec2 neighborCoords = tileCoords + neighborOffset;
        if (!scWorld.IsTileVisible(neighborCoords))
        {
            continue;
        }
        Tile& neighborTile = scWorld.m_tiles.GetRef(neighborCoords);
        if (!neighborTile.IsLightingDirty()) // Already queued otherwise
        {
            neighborTile.SetLightingDirty(true);
            dirtyQueue.push_back(scWorld.m_tiles.GetIndexForCoords(neighborCoords));
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SLighting::Run(SystemContext const& context) const
{
    // Write Dependencies
    SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();
    SCWorld& scWorld = context.GetSingleton<SCWorld>();
    SCLighting& scLighting = context.GetSingleton<SCLighting>();

    if (!scWorld.m_isLightingDirty)
    {
        return;
    }

    scWorld.m_isLightingDirty = false;

    LightingConstants lightingConstants;
    Rgba8::White.GetAsFloats(lightingConstants.m_ambientLightTint);
    Rgba8::Gainsboro.GetAsFloats(lightingConstants.m_outdoorLightTint);
    Rgba8::LightOrange.GetAsFloats(lightingConstants.m_indoorLightTint);
    lightingConstants.m_ambientLightIntensity = 1.0f; // 0 = pitch black, 1 = full brightness
    lightingConstants.m_isLightingEnabled = scLighting.m_isLightingEnabled ? 1 : 0;

    ConstantBuffer* lightingCbo = renderer.GetConstantBuffer(scRenderer.m_lightingConstantsBuffer);
    lightingCbo->Update(lightingConstants);

    // Queue every visible tile already marked dirty. From here on a tile is in the queue exactly when its
    // Lighting_Dirty flag is set, so checking the flag stops it being queued twice.
    std::vector<int>& dirtyQueue = scLighting.m_dirtyLightingQueue;
    dirtyQueue.clear();

    for (int y = StaticWorldSettings::s_visibleWorldBeginIndexY; y <= StaticWorldSettings::s_visibleWorldEndIndexY; ++y)
    {
        for (int x = StaticWorldSettings::s_visibleWorldBeginIndexX; x <= StaticWorldSettings::s_visibleWorldEndIndexX; ++x)
        {
            Tile const& tile = scWorld.m_tiles.GetRef(IntVec2(x, y));
            if (tile.IsLightingDirty())
            {
                dirtyQueue.push_back(scWorld.m_tiles.GetIndexForCoords(x, y));
            }
        }
    }

    // First in, first out. The order doesn't change the result: each tile settles to max(its own light, brightest
    // neighbor - 1), and there's only one lighting state where every tile satisfies that.
    for (size_t queueIndex = 0; queueIndex < dirtyQueue.size(); ++queueIndex)
    {
        int tileIndex = dirtyQueue[queueIndex];
        IntVec2 tileCoords = scWorld.m_tiles.GetCoordsForIndex(tileIndex);

        Tile& tile = scWorld.m_tiles.GetRef(tileIndex);
        tile.SetLightingDirty(false);

        uint8_t correctIndoorLighting = 0;
        uint8_t correctOutdoorLighting = 0;
        GetCorrectLighting(scWorld, tileCoords, tile, correctIndoorLighting, correctOutdoorLighting);
        if (correctIndoorLighting == tile.GetIndoorLighting() && correctOutdoorLighting == tile.GetOutdoorLighting())
        {
            continue;
        }

        tile.SetIndoorLighting(correctIndoorLighting);
        tile.SetOutdoorLighting(correctOutdoorLighting);
        tile.SetVertsDirty(true);
        scWorld.m_isVBODirty = true;
        QueueNeighbors(scWorld, tileCoords, dirtyQueue);
    }

    dirtyQueue.clear();

    scWorld.GenerateLightmap(renderer);
}



//----------------------------------------------------------------------------------------------------------------------
bool SLighting::ToggleLighting(NamedProperties&)
{
	SCLighting& scLighting = g_ecs->GetSingleton<SCLighting>();
	scLighting.m_isLightingEnabled = !scLighting.m_isLightingEnabled;

    SCWorld& scWorld = g_ecs->GetSingleton<SCWorld>();
    scWorld.m_isLightingDirty = true;

    return false;
}
