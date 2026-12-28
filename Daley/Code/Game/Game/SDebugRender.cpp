// Bradley Christensen - 2022-2026
#include "SDebugRender.h"
#include "Ability.h"
#include "CAbility.h"
#include "CCollision.h"
#include "CPlaceable.h"
#include "CRender.h"
#include "CTransform.h"
#include "SCCamera.h"
#include "SCCollision.h"
#include "SCDebug.h"
#include "SCFlowField.h"
#include "SCRenderer.h"
#include "SCWorld.h"
#include "FlowField.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"



//----------------------------------------------------------------------------------------------------------------------
void SDebugRender::Startup()
{
	m_runOnMainThread = true; // Draws
    AddWriteAllDependencies();

    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    scDebug.m_frameUntexVerts = renderer.MakeVertexBuffer<Vertex_PCU>();
    scDebug.m_frameDefaultFontVerts = renderer.MakeVertexBuffer<Vertex_PCU>();

    DevConsoleUtils::AddDevConsoleCommand("DebugRenderGrid", &SDebugRender::DebugRenderGrid);
    DevConsoleUtils::AddDevConsoleCommand("DebugRenderEdges", &SDebugRender::DebugRenderEdges);
    DevConsoleUtils::AddDevConsoleCommand("DebugTileTags", &SDebugRender::DebugTileTags, "Tag", DevConsoleArgType::String);
    DevConsoleUtils::AddDevConsoleCommand("DebugRenderCostField", &SDebugRender::DebugRenderCostField);
    DevConsoleUtils::AddDevConsoleCommand("DebugRenderDistanceField", &SDebugRender::DebugRenderDistanceField);
    DevConsoleUtils::AddDevConsoleCommand("DebugRenderFlowField", &SDebugRender::DebugRenderFlowField);
    DevConsoleUtils::AddDevConsoleCommand("DebugRenderCollision", &SDebugRender::DebugRenderCollision);
    DevConsoleUtils::AddDevConsoleCommand("DebugRenderCollisionHash", &SDebugRender::DebugRenderCollisionHash);
    DevConsoleUtils::AddDevConsoleCommand("DebugRenderAbilities", &SDebugRender::DebugRenderAbilities);
}



//----------------------------------------------------------------------------------------------------------------------
void SDebugRender::Shutdown() const
{
    SCDebug const& scDebug = g_ecs->GetSingleton<SCDebug>();
    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    renderer.ReleaseVertexBuffer(scDebug.m_frameDefaultFontVerts);
    renderer.ReleaseVertexBuffer(scDebug.m_frameUntexVerts);

    DevConsoleUtils::RemoveDevConsoleCommand("DebugRenderGrid", &SDebugRender::DebugRenderGrid);
    DevConsoleUtils::RemoveDevConsoleCommand("DebugRenderEdges", &SDebugRender::DebugRenderEdges);
    DevConsoleUtils::RemoveDevConsoleCommand("DebugTileTags", &SDebugRender::DebugTileTags);
    DevConsoleUtils::RemoveDevConsoleCommand("DebugRenderCostField", &SDebugRender::DebugRenderCostField);
    DevConsoleUtils::RemoveDevConsoleCommand("DebugRenderDistanceField", &SDebugRender::DebugRenderDistanceField);
    DevConsoleUtils::RemoveDevConsoleCommand("DebugRenderFlowField", &SDebugRender::DebugRenderFlowField);
    DevConsoleUtils::RemoveDevConsoleCommand("DebugRenderCollision", &SDebugRender::DebugRenderCollision);
    DevConsoleUtils::RemoveDevConsoleCommand("DebugRenderCollisionHash", &SDebugRender::DebugRenderCollisionHash);
    DevConsoleUtils::RemoveDevConsoleCommand("DebugRenderAbilities", &SDebugRender::DebugRenderAbilities);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForTileTags(VertexBuffer& untexturedVerts, SCWorld const& world, SCDebug const& scDebug)
{
    Rgba8 const highlightTint = Rgba8(0, 255, 255, 127);
    world.ForEachPlayableTile([&](IntVec2 const& tileCoords)
    {
        Tile const& tile = world.m_tiles.Get(tileCoords);
        if ((tile.m_tags & scDebug.m_debugTileTags) != 0)
        {
            VertexUtils::AddVertsForAABB2(untexturedVerts, world.GetTileBounds(tileCoords), highlightTint);
        }
        return true; // keep iterating
    });
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForCostField(VertexBuffer& untexturedVerts, SCWorld const& world)
{
    world.ForEachPlayableTile([&](IntVec2 const& tileCoords)
    {
        if (world.IsTileOnPath(tileCoords))
        {
            uint8_t const cost = world.GetTileCost(world.m_tiles.GetIndexForCoords(tileCoords)); // The flow field only fills cost for walkable tiles, and this also shows solid ones
            float const t = MathUtils::RangeMapClamped(static_cast<float>(cost), 0.f, 255.f, 0.f, 1.f);
            Rgba8 const tint = Rgba8::Lerp(Rgba8(0, 255, 0, 100), Rgba8(255, 0, 0, 100), t);
            VertexUtils::AddVertsForAABB2(untexturedVerts, world.GetTileBounds(tileCoords), tint);
        }
        return true; // keep iterating
    });
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForDistanceField(VertexBuffer& fontVerts, Font const& font, SCWorld const& world, FlowField const& flowField)
{
    world.ForEachPlayableTile([&](IntVec2 const& tileCoords)
    {
        if (world.IsTileOnPath(tileCoords))
        {
            float const distance = flowField.m_distanceField.Get(tileCoords);
            float const t = MathUtils::RangeMapClamped(distance, 0.f, 100.f, 0.f, 1.f);
            Rgba8 const tint = Rgba8::Lerp(Rgba8::Green, Rgba8::Red, t);
            std::string const distanceText = StringUtils::StringF("%.2f", distance);
            AABB2 const tileBounds = world.GetTileBounds(tileCoords);
            font.AddVertsForAlignedText2D(fontVerts, tileBounds.GetCenter(), Vec2::ZeroVector, 0.5f, distanceText, tint);
        }
        return true; // keep iterating
    });
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForFlowField(VertexBuffer& untexturedVerts, SCWorld const& world, FlowField const& flowField)
{
    world.ForEachPlayableTile([&](IntVec2 const& tileCoords)
    {
        if (world.IsTileOnPath(tileCoords))
        {
            Vec2 const tileCenter = world.GetTileBounds(tileCoords).GetCenter();
            Vec2 const gradient = flowField.m_gradient.Get(tileCoords);
            VertexUtils::AddVertsForArrow2D(untexturedVerts, tileCenter - gradient * 0.33f, tileCenter + gradient * 0.33f, 0.075f, Rgba8::Yellow);
        }
        return true; // keep iterating
    });
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForCollision(VertexBuffer& untexturedVerts, SystemContext const& context)
{
    auto& collStorage = context.GetArrayStorageConst<CCollision>();
    auto& renderStorage = context.GetArrayStorageConst<CRender>();
    auto& transStorage = context.GetArrayStorageConst<CTransform>();

    for (auto it = context.Iterate<CCollision, CTransform, CRender>(); it.IsValid(); ++it)
    {
        CTransform const& transform = transStorage[it];
        CCollision const& collision = collStorage[it];
        CRender const& render = renderStorage[it];

        VertexUtils::AddVertsForWireDisc2D(untexturedVerts, transform.m_pos, collision.m_radius, 0.05f, 8, Rgba8::Magenta);
        VertexUtils::AddVertsForWireDisc2D(untexturedVerts, render.GetRenderPosition(), render.m_renderRadius, 0.05f, 8, Rgba8::Cyan);
    }
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForCollisionHash(VertexBuffer& untexturedVerts, VertexBuffer& fontVerts, Font const& font, SCWorld const& world, SCCollision const& scCollision)
{
    int const numTiles = static_cast<int>(scCollision.GetLayer(EnemyLayer::All).m_bucketIndices.size());
    for (int tileIndex = 0; tileIndex < numTiles; ++tileIndex)
    {
        int const numEnemiesInBucket = world.m_numEnemiesInTile.Get(tileIndex);
        if (numEnemiesInBucket == 0)
        {
            continue;
        }
        IntVec2 const tileCoords = world.m_tiles.GetCoordsForIndex(tileIndex);
        AABB2 const tileBounds = world.GetTileBounds(tileCoords);
        float const t = MathUtils::RangeMapClamped(static_cast<float>(numEnemiesInBucket), 0.f, 10.f, 0.f, 1.f);
        VertexUtils::AddVertsForAABB2(untexturedVerts, tileBounds, Rgba8::Lerp(Rgba8::Green, Rgba8::Red, t));
        std::string const numEntitiesText = StringUtils::StringF("%i", numEnemiesInBucket);
        font.AddVertsForAlignedText2D(fontVerts, tileBounds.GetCenter(), Vec2::ZeroVector, 0.5f, numEntitiesText, Rgba8::White);
    }
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForAbilities(VertexBuffer& untexturedVerts, SystemContext const& context)
{
    auto& abilityStorage = context.GetMapStorageConst<CAbility>();
    auto& transStorage = context.GetArrayStorageConst<CTransform>();

    for (auto it = context.Iterate<CAbility, CPlaceable, CTransform>(); it.IsValid(); ++it)
    {
        CTransform const& transform = transStorage[it];
        CAbility const& abilityComponent = abilityStorage[it];

        VertexUtils::AddVertsForDisc2D(untexturedVerts, transform.m_pos, 0.25f, 8, Rgba8::Red);
        for (Ability const* ability : abilityComponent.m_abilities)
        {
            ability->AddDebugVerts(untexturedVerts, context, abilityComponent);
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SDebugRender::Run(SystemContext const& context) const
{
    // Write Dependencies
    SCDebug const& scDebug = context.GetSingleton<SCDebug>();
    SCCamera& scCamera = context.GetSingleton<SCCamera>();
    SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    // Read Dependencies
    SCWorld const& world = context.GetSingletonConst<SCWorld>();
    SCCollision const& scCollision = context.GetSingletonConst<SCCollision>();
    FlowField const& toGoalFlowField = context.GetSingletonConst<SCFlowField>().m_toGoalFlowField;

    Font const* font = renderer.GetDefaultFont();
    if (!font)
    {
        return;
    }

    VertexBuffer& untexturedVerts = *renderer.GetVertexBuffer(scDebug.m_frameUntexVerts);
    VertexBuffer& defaultFontVerts = *renderer.GetVertexBuffer(scDebug.m_frameDefaultFontVerts);

    if (scDebug.m_debugRenderGrid)
    {
        renderer.BeginCamera(&scCamera.m_worldCamera); // Don't rely on the previous system's camera
        renderer.BindTexture();
        renderer.BindShader();
        renderer.DrawVertexBuffer(world.m_debugVBO);
    }

    scCamera.m_clampVisionToVisibleWorld = !scDebug.m_debugRenderEdges;

    if (scDebug.m_debugTileTags != 0)
    {
        AddVertsForTileTags(untexturedVerts, world, scDebug);
    }
    if (scDebug.m_debugRenderCostField)
    {
        AddVertsForCostField(untexturedVerts, world);
    }
    if (scDebug.m_debugRenderDistanceField)
    {
        AddVertsForDistanceField(defaultFontVerts, *font, world, toGoalFlowField);
    }
    if (scDebug.m_debugRenderFlowField)
    {
        AddVertsForFlowField(untexturedVerts, world, toGoalFlowField);
    }
    if (scDebug.m_debugRenderCollision)
    {
        AddVertsForCollision(untexturedVerts, context);
    }
    if (scDebug.m_debugRenderCollisionHash)
    {
        AddVertsForCollisionHash(untexturedVerts, defaultFontVerts, *font, world, scCollision);
    }
    if (scDebug.m_debugRenderAbilities)
    {
        AddVertsForAbilities(untexturedVerts, context);
    }

    renderer.BeginCamera(&scCamera.m_worldCamera);

    renderer.BindTexture();
    renderer.BindShader();
    renderer.DrawVertexBuffer(untexturedVerts);

    font->SetRendererState(*g_renderer);
    renderer.DrawVertexBuffer(defaultFontVerts);

    untexturedVerts.ClearVerts();
    defaultFontVerts.ClearVerts();
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugRenderGrid(NamedProperties&)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
    scDebug.m_debugRenderGrid = !scDebug.m_debugRenderGrid;
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugRenderEdges(NamedProperties&)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
    scDebug.m_debugRenderEdges = !scDebug.m_debugRenderEdges;
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugTileTags(NamedProperties& args)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
	Name tag = args.Get("Tag", "");

    Tile fakeTile;
	fakeTile.m_tags = scDebug.m_debugTileTags;
    
    if (tag == "solid")
	{
		fakeTile.SetIsSolid(!fakeTile.IsSolid());
	}
    else if (tag == "occupied")
	{
		fakeTile.SetIsOccupied(!fakeTile.IsOccupied());
	}
    else if (tag == "goal")
    {
		fakeTile.SetIsGoal(!fakeTile.IsGoal());
    }
    else if (tag == "path")
    {
		fakeTile.SetIsPath(!fakeTile.IsPath());
    }
    else if (tag == "lightingDirty")
    {
        fakeTile.SetLightingDirty(!fakeTile.IsLightingDirty());
    }
    else if (tag == "vboDirty")
    {
        fakeTile.SetVertsDirty(!fakeTile.IsVertsDirty());
    }

	scDebug.m_debugTileTags = fakeTile.m_tags;
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugRenderCostField(NamedProperties&)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
    scDebug.m_debugRenderCostField = !scDebug.m_debugRenderCostField;
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugRenderDistanceField(NamedProperties&)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
    scDebug.m_debugRenderDistanceField = !scDebug.m_debugRenderDistanceField;
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugRenderFlowField(NamedProperties&)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
    scDebug.m_debugRenderFlowField = !scDebug.m_debugRenderFlowField;
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugRenderCollision(NamedProperties&)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
    scDebug.m_debugRenderCollision = !scDebug.m_debugRenderCollision;
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugRenderCollisionHash(NamedProperties&)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
    scDebug.m_debugRenderCollisionHash = !scDebug.m_debugRenderCollisionHash;
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugRender::DebugRenderAbilities(NamedProperties&)
{
    SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
    scDebug.m_debugRenderAbilities = !scDebug.m_debugRenderAbilities;
    return false;
}
