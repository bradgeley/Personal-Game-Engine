// Bradley Christensen - 2022-2026
#include "SDebugOverlay.h"
#include "AttributeDef.h"
#include "CAbility.h"
#include "CCollision.h"
#include "CEnemy.h"
#include "CEntityName.h"
#include "CHealth.h"
#include "CMovement.h"
#include "CProjectile.h"
#include "CPlaceable.h"
#include "CTags.h"
#include "CTime.h"
#include "CTransform.h"
#include "Game/Framework/EngineBuildPreferences.h"
#include "SCCamera.h"
#include "SCDebug.h"
#include "SCInputSystem.h"
#include "SCRenderer.h"
#include "SCRunData.h"
#include "SCWaves.h"
#include "SCWorld.h"
#include "SGoal.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Renderer/Camera.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"




//----------------------------------------------------------------------------------------------------------------------
struct DebugOverlayLine
{
	std::string m_text;
	Rgba8 m_color = Rgba8::White;
};



//----------------------------------------------------------------------------------------------------------------------
void SDebugOverlay::Startup()
{
	m_runOnMainThread = true; // Draws
    AddWriteAllDependencies();

	DevConsoleUtils::AddDevConsoleCommand("ToggleDebugOverlay", &SDebugOverlay::ToggleDebugOverlay);
}



//----------------------------------------------------------------------------------------------------------------------
void SDebugOverlay::Shutdown() const
{
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleDebugOverlay", &SDebugOverlay::ToggleDebugOverlay);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddOverlayLine(std::vector<DebugOverlayLine>& lines, std::string const& text, Rgba8 const& color = Rgba8::White)
{
	lines.push_back({ text, color });
}



//----------------------------------------------------------------------------------------------------------------------
static void AddOverlayHeader(std::vector<DebugOverlayLine>& lines, std::string const& text)
{
	AddOverlayLine(lines, "");
	AddOverlayLine(lines, text, Rgba8::Yellow);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddMissionLines(std::vector<DebugOverlayLine>& lines, RunData const& runData)
{
	int const numMissions = static_cast<int>(runData.m_missionGenData.size());
	char const* biomeName = "(none)";
	char const* mapName = "(none)";
	if (runData.m_missionIndex >= 0 && runData.m_missionIndex < numMissions)
	{
		MissionGenData const& missionGenData = runData.m_missionGenData[runData.m_missionIndex];
		biomeName = missionGenData.m_biomeName.ToCStr();
		mapName = missionGenData.m_mapName.ToCStr();
	}

	AddOverlayHeader(lines, "Current Mission");
	AddOverlayLine(lines, StringUtils::StringF("Biome: %s", biomeName));
	AddOverlayLine(lines, StringUtils::StringF("Map: %s", mapName));
	AddOverlayLine(lines, StringUtils::StringF("Run Seed: %d", runData.m_seed));
	AddOverlayLine(lines, StringUtils::StringF("Mission Seed: %d", runData.m_seed + runData.m_missionIndex));
	AddOverlayLine(lines, StringUtils::StringF("Current Mission: %d/%d", runData.m_missionIndex + 1, numMissions));
}



//----------------------------------------------------------------------------------------------------------------------
static char const* GetWavesStateText(SCWaves const& waves)
{
	if (!waves.m_wavesStarted)
	{
		return "Not Started";
	}
	return waves.m_wavesFinished ? "Finished" : "In Progress";
}



//----------------------------------------------------------------------------------------------------------------------
static void AddWaveLines(std::vector<DebugOverlayLine>& lines, SCWaves const& waves)
{
	AddOverlayHeader(lines, "Waves");
	AddOverlayLine(lines, StringUtils::StringF("Waves: %s", GetWavesStateText(waves)));
	AddOverlayLine(lines, StringUtils::StringF("Current Wave: %d/%d", waves.m_currentWaveIndex, static_cast<int>(waves.m_waves.size())));
	if (!waves.m_waves.empty() && !waves.m_waves.back().m_waveStreams.empty())
	{
		WaveStream const& lastStream = waves.m_waves.back().m_waveStreams[0];
		AddOverlayLine(lines, StringUtils::StringF("Last Wave: %s x%d", lastStream.m_entityName.ToCStr(), lastStream.m_numEntities));
	}
	AddOverlayLine(lines, StringUtils::StringF("Time Until Next Wave: %.1f", waves.m_waveTimer.GetRemainingSeconds()), Rgba8::Yellow);
	for (ActiveWaveStream const& activeStream : waves.m_activeStreams)
	{
		WaveStream const& stream = activeStream.m_entityStream;
		AddOverlayLine(lines, StringUtils::StringF("Active Stream: %s (%d/%d)", stream.m_entityName.ToCStr(), activeStream.m_numSpawned, stream.m_numEntities));
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void AddRunLines(std::vector<DebugOverlayLine>& lines, RunData const& runData)
{
	// Static / Generated Run Data
	AddOverlayHeader(lines, "Run Data");
	AddOverlayLine(lines, StringUtils::StringF("Num Run Modifier Defs: %d", static_cast<int>(runData.m_runModifierPool.m_runModifierDefs.size())));
	AddOverlayLine(lines, StringUtils::StringF("Seed: %d", runData.m_seed));
	AddOverlayLine(lines, StringUtils::StringF("Mode: %s", runData.m_mode == GameMode::Endless ? "Endless" : "Journey"));
	AddOverlayLine(lines, StringUtils::StringF("Num Missions: %d", static_cast<int>(runData.m_missionGenData.size())));
	for (size_t i = 0; i < runData.m_missionGenData.size(); ++i)
	{
		MissionGenData const& missionGenData = runData.m_missionGenData[i];
		AddOverlayLine(lines, StringUtils::StringF("Mission %d: %s (Biome: %s)", static_cast<int>(i), missionGenData.m_mapName.ToCStr(), missionGenData.m_biomeName.ToCStr()));
	}

	// Non-Resettable Data
	AddOverlayHeader(lines, "Non-Resettable Data");
	ExperienceLevelData const levelData = runData.GetCurrentLevelData();
	AddOverlayLine(lines, StringUtils::StringF("Mission Index: %d", runData.m_missionIndex));
	AddOverlayLine(lines, StringUtils::StringF("Level: %d%s (%.1f%%, %.0f/%.0f)", levelData.m_level, levelData.m_isMaxLevel ? " (Max)" : "", levelData.m_percentIntoLevel * 100.f, levelData.m_experienceIntoLevel, levelData.m_experienceNeededForNextLevel));
	AddOverlayLine(lines, StringUtils::StringF("Modifier Choices Completed: %d", runData.m_numModifierChoicesCompleted));
	AddOverlayLine(lines, StringUtils::StringF("Active Run Modifiers: %d", static_cast<int>(runData.m_activeRunModifiers.size())));
	for (size_t i = 0; i < runData.m_placeableTowers.size(); ++i)
	{
		PlaceableTower const& tower = runData.m_placeableTowers[i];
		AddOverlayLine(lines, StringUtils::StringF("Placeable Tower %d: %s / %s Cost: %.1f (Base: %.1f)", static_cast<int>(i), tower.m_towerName.ToCStr(), tower.m_flavorName.ToCStr(), tower.m_cost, tower.m_baseCost));
	}

	AddOverlayHeader(lines, "RunData Attributes");
	for (size_t i = 0; i < runData.m_attributes.m_count; ++i)
	{
		Name attrName = runData.m_attributes.m_keys[i];
		AttributeDef const* attrDef = AttributeDef::GetAttributeDef(attrName);
		ASSERT_OR_DIE(attrDef, StringUtils::StringF("AttributeDef not found for attribute name: %s", attrName.ToCStr()));
		Name const& displayName = attrDef->m_displayInfo.m_displayName;
		std::string formattedValue = AttributeUtils::FormatAttribute(attrName, runData.m_attributes.m_values[i]);
		AddOverlayLine(lines, StringUtils::StringF("%s = %s", displayName.ToCStr(), formattedValue.c_str()));
	}

	// Persistent / Transient State
	AddOverlayHeader(lines, "Persistent / Transient State");
	AddOverlayLine(lines, StringUtils::StringF("Current Time Dilation: %.2f", runData.m_currentTimeDilation));
	AddOverlayLine(lines, StringUtils::StringF("Wants Modifier Choice: %s", runData.m_wantsModifierChoice ? "true" : "false"));
	AddOverlayLine(lines, StringUtils::StringF("Needs Modifier Recalculation: %s", runData.m_needsModifierRecalculation ? "true" : "false"));
}



//----------------------------------------------------------------------------------------------------------------------
// Lays out all lines evenly across the columns, spacing columns by the width of their widest line
//
static void AddVertsForOverlayLines(VertexBuffer& fontVerts, Font const& font, AABB2 const& screenBounds, std::vector<DebugOverlayLine> const& lines)
{
	constexpr float textHeight = 25.f;
	constexpr float spaceBetweenLines = textHeight + 5.f;
	constexpr float spaceBetweenColumns = 50.f;
	constexpr float leftSidePadding = 200.f;
	constexpr float topPadding = 110.f;
	constexpr int numColumns = 2;

	Vec2 const linesTopLeft = screenBounds.GetTopLeft() + Vec2(leftSidePadding, -topPadding);
	int const numLines = static_cast<int>(lines.size());
	int const numLinesPerColumn = (numLines + numColumns - 1) / numColumns;

	// Find the widest line in each column
	std::array<float, numColumns> columnWidths = {};
	for (int lineIndex = 0; lineIndex < numLines; ++lineIndex)
	{
		int const columnIndex = lineIndex / numLinesPerColumn;
		float const lineWidth = font.GetLineWidth(textHeight, lines[lineIndex].m_text);
		columnWidths[columnIndex] = MathUtils::Max(columnWidths[columnIndex], lineWidth);
	}

	// Each column starts after the previous column's widest line, plus spacing
	std::array<float, numColumns> columnStartXs = {};
	for (int columnIndex = 1; columnIndex < numColumns; ++columnIndex)
	{
		columnStartXs[columnIndex] = columnStartXs[columnIndex - 1] + columnWidths[columnIndex - 1] + spaceBetweenColumns;
	}

	for (int lineIndex = 0; lineIndex < numLines; ++lineIndex)
	{
		int const columnIndex = lineIndex / numLinesPerColumn;
		int const rowIndex = lineIndex % numLinesPerColumn;
		DebugOverlayLine const& line = lines[lineIndex];
		Vec2 const linePos = linesTopLeft + Vec2(columnStartXs[columnIndex], -spaceBetweenLines * static_cast<float>(rowIndex));
		font.AddVertsForAlignedText2D(fontVerts, linePos, Vec2(1.f, -1.f), textHeight, line.m_text, line.m_color);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Towers count as hovered anywhere on their tiles, everything else within its collision radius
//
static bool IsHovered(SystemContext const& context, EntityID entity, Vec2 const& entityPos, float& out_radius)
{
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();

	out_radius = 1.f;
	if (CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(entity))
	{
		IntVec2 const botLeftTile = placeable->m_botLeftTile;
		IntVec2 const topRightTile = botLeftTile + placeable->m_dims - IntVec2(1, 1);
		IntVec2 const mouseTile = world.GetTileCoordsAtWorldPos(scInput.m_mouseWorldLocation);
		return mouseTile.x >= botLeftTile.x && mouseTile.x <= topRightTile.x && mouseTile.y >= botLeftTile.y && mouseTile.y <= topRightTile.y;
	}

	if (CCollision const* collision = context.GetComponentConst<CCollision>(entity))
	{
		out_radius = collision->m_radius;
	}
	return scInput.m_mouseWorldLocation.GetDistanceSquaredTo(entityPos) <= MathUtils::Square(out_radius);
}



//----------------------------------------------------------------------------------------------------------------------
static std::string GetEntityDebugString(SystemContext const& context, EntityID entity, CTags const& tags)
{
	EntityDebugContext debugContext(entity, context);

	if (CAbility const* ability = context.GetComponentConst<CAbility>(entity))
	{
		ability->AppendDebugString(debugContext);
	}
	if (CHealth const* health = context.GetComponentConst<CHealth>(entity))
	{
		health->AppendDebugString(debugContext);
	}
	if (CMovement const* movement = context.GetComponentConst<CMovement>(entity))
	{
		movement->AppendDebugString(debugContext);
	}
	if (CTime const* time = context.GetComponentConst<CTime>(entity))
	{
		time->AppendDebugString(debugContext.m_debugString);
	}
	if (CProjectile const* projectile = context.GetComponentConst<CProjectile>(entity))
	{
		projectile->AppendDebugString(debugContext);
	}
	if (CEnemy const* enemy = context.GetComponentConst<CEnemy>(entity))
	{
		float const damage = SGoal::GetDamageToPlayer(tags, enemy->m_rarity) * enemy->m_leakDamageMultiplier;
		if (damage > 0.f)
		{
			debugContext.m_debugString += StringUtils::StringF("Player Damage: %.1f\n", damage);
		}
	}
	tags.AppendDebugString(debugContext.m_debugString);

	if (debugContext.m_debugString.empty())
	{
		debugContext.m_debugString = "No Debug Info Available";
	}
	StringUtils::TrimTrailingWhitespace(debugContext.m_debugString);
	return debugContext.m_debugString;
}



//----------------------------------------------------------------------------------------------------------------------
static void MoveCardOntoScreen(AABB2& cardBounds, AABB2 const& screenBounds)
{
	Vec2 offset = Vec2::ZeroVector;
	if (cardBounds.maxs.x > screenBounds.maxs.x)
	{
		offset.x = screenBounds.maxs.x - cardBounds.maxs.x;
	}
	else if (cardBounds.mins.x < screenBounds.mins.x)
	{
		offset.x = screenBounds.mins.x - cardBounds.mins.x;
	}
	if (cardBounds.maxs.y > screenBounds.maxs.y)
	{
		offset.y = screenBounds.maxs.y - cardBounds.maxs.y;
	}
	else if (cardBounds.mins.y < screenBounds.mins.y)
	{
		offset.y = screenBounds.mins.y - cardBounds.mins.y;
	}
	cardBounds.Translate(offset);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForEntityCard(VertexBuffer& untexVerts, VertexBuffer& fontVerts, Font const& font, AABB2 const& screenBounds, Vec2 const& cardMins,
	EntityID entity, std::string const& entityName, std::string const& debugString)
{
	constexpr float titleLineHeight = 33.f;
	constexpr float textLineHeight = 25.f;
	constexpr float textLineSpacingRatio = 0.167f;
	constexpr float edgeWidth = 5.f;
	constexpr float titleSpacing = 20.f;
	constexpr float minCardSize = 300.f;

	Strings const splitLines = StringUtils::SplitStringOnDelimiter(debugString, '\n');
	float const numLines = static_cast<float>(splitLines.size());
	float const textHeight = titleLineHeight + titleSpacing + textLineHeight * numLines + textLineSpacingRatio * textLineHeight * (numLines - 1.f);
	float const cardHeight = MathUtils::Max(minCardSize, textHeight + edgeWidth * 2.f);

	float widestLine = font.GetLineWidth(titleLineHeight, entityName);
	for (std::string const& line : splitLines)
	{
		widestLine = MathUtils::Max(widestLine, font.GetLineWidth(textLineHeight, line));
	}
	float const cardWidth = MathUtils::Max(minCardSize, widestLine + edgeWidth * 2.f);

	AABB2 cardBounds = AABB2(cardMins, cardMins + Vec2(cardWidth, cardHeight));
	MoveCardOntoScreen(cardBounds, screenBounds);

	// Background
	VertexUtils::AddVertsForAABB2(untexVerts, cardBounds, Rgba8::DarkGray);

	// Background Outline
	VertexUtils::AddVertsForWireBox2D(untexVerts, cardBounds, edgeWidth, Rgba8::Black);

	// Title (def + entity ID)
	std::string const title = entityName + StringUtils::StringF(" (ID: %u, gen %u)", entity.GetIndex(), entity.GetGeneration());
	font.AddVertsForAlignedText2D(fontVerts, cardBounds.GetTopLeft() + Vec2(edgeWidth, -edgeWidth), Vec2(1.f, -1.f), titleLineHeight, title, Rgba8::White);

	// Debug Information
	Vec2 const textDims = font.GetTextDims(textLineHeight, textLineSpacingRatio, debugString);
	float const textStartHeightOffset = -edgeWidth - titleLineHeight - titleSpacing;
	Vec2 offset;
	offset.x = -(cardBounds.GetWidth() - textDims.x) + edgeWidth;
	offset.y = (cardBounds.GetHeight() - textDims.y) + textStartHeightOffset;
	font.AddVertsForAlignedText2D(fontVerts, cardBounds.GetBottomRight() + offset, Vec2(-1.f, 1.f), textLineHeight, debugString, Rgba8::White, textLineSpacingRatio);
}



//----------------------------------------------------------------------------------------------------------------------
// Only the first one, if several are under the mouse
//
static void AddVertsForHoveredEntity(SystemContext const& context, VertexBuffer& untexVerts, VertexBuffer& fontVerts, Font const& font)
{
	SCCamera const& scCamera = context.GetSingletonConst<SCCamera>();
	Camera const& screenCamera = scCamera.m_uiCamera;
	auto& tagsStorage = context.GetArrayStorageConst<CTags>();
	auto& transStorage = context.GetArrayStorageConst<CTransform>();
	auto& nameStorage = context.GetArrayStorageConst<CEntityName>();

	for (auto it = context.Iterate<CTags, CTransform, CEntityName>(); it.IsValid(); ++it)
	{
		EntityID const entity = it.GetEntityID();
		CTransform const& transform = transStorage[it];

		float radius = 0.f;
		if (!IsHovered(context, entity, transform.m_pos, radius))
		{
			continue;
		}

		CTags const& tags = tagsStorage[it];
		CEntityName const& entityName = nameStorage[it];

		Vec2 const cardMins = scCamera.m_worldCamera.WorldToScreenRelativeOrtho(transform.m_pos + Vec2(radius, radius)) * screenCamera.GetOrthoDimensions2D();
		std::string const debugString = GetEntityDebugString(context, entity, tags);
		AddVertsForEntityCard(untexVerts, fontVerts, font, screenCamera.GetOrthoBounds2D(), cardMins, entity, entityName.m_defName.ToString(), debugString);
		return;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SDebugOverlay::Run(SystemContext const& context) const
{
	// Write Dependencies
	SCDebug& scDebug = context.GetSingleton<SCDebug>();
	Renderer& renderer = *context.GetSingleton<SCRenderer>().GetRenderer();

	// Read Dependencies
	SCCamera const& scCamera = context.GetSingletonConst<SCCamera>();
	SCWaves const& waves = context.GetSingletonConst<SCWaves>();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;
	InputSystem const& input = *context.GetSingletonConst<SCInputSystem>().GetInputSystem();

	if (input.IsKeyDown(KeyCode::Ctrl) && input.WasKeyJustPressed('D'))
	{
		scDebug.m_debugOverlayEnabled = !scDebug.m_debugOverlayEnabled;
	}

	if (!scDebug.m_debugOverlayEnabled)
	{
		return;
	}

	VertexBuffer& untexVerts = *renderer.GetVertexBuffer(scDebug.m_frameUntexVerts);
	VertexBuffer& fontVerts = *renderer.GetVertexBuffer(scDebug.m_frameDefaultFontVerts);
	Font const* font = renderer.GetDefaultFont();
	if (!font)
	{
		return;
	}

	Camera const& screenCamera = scCamera.m_uiCamera;
	AABB2 const screenBounds = screenCamera.GetOrthoBounds2D();

	// Add transparent black background
	VertexUtils::AddVertsForAABB2(untexVerts, screenBounds, Rgba8(0, 0, 0, 120), AABB2::ZeroToOne);

	static std::vector<DebugOverlayLine> lines;
	lines.clear();
	AddOverlayLine(lines, "Debug Overlay Enabled", Rgba8::Yellow);
	AddOverlayLine(lines, StringUtils::StringF("Total Entities: %d", context.NumEntities()));
	AddOverlayLine(lines, StringUtils::StringF("Remaining Enemies: %d", waves.m_remainingEnemies));
	AddOverlayLine(lines, StringUtils::StringF("God Mode: %s", runData.m_godMode ? "Enabled" : "Disabled"));
	AddMissionLines(lines, runData);
	AddWaveLines(lines, waves);
	AddRunLines(lines, runData);

	#if defined(DEBUG_NAMES)
	AddOverlayHeader(lines, "Name Debug Info");
	AddOverlayLine(lines, StringUtils::StringF("Name Read Lock Count: %d", Name::s_readLockCount.load()));
	AddOverlayLine(lines, StringUtils::StringF("Name Write Lock Count: %d", Name::s_writeLockCount.load()));
	#endif

	AddVertsForOverlayLines(fontVerts, *font, screenBounds, lines);
	AddVertsForHoveredEntity(context, untexVerts, fontVerts, *font);

	renderer.BeginCamera(&screenCamera);

	// Render->clear debug verts
	renderer.BindTexture();
	renderer.BindShader();
	renderer.DrawVertexBuffer(untexVerts);
	untexVerts.ClearVerts();

	// Render->clear debug text verts
	font->SetRendererState(*g_renderer);
	renderer.DrawVertexBuffer(fontVerts);
	fontVerts.ClearVerts();
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugOverlay::ToggleDebugOverlay(NamedProperties&)
{
	SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
	scDebug.m_debugOverlayEnabled = !scDebug.m_debugOverlayEnabled;
	return false;
}