// Bradley Christensen - 2022-2026
#include "RunState.h"
#include "AbilityDef.h"
#include "AttributeDef.h"
#include "BiomeDef.h"
#include "CommonNames.h"
#include "EnemyAffixDef.h"
#include "FlavorDef.h"
#include "TileDef.h"
#include "MapGeneratorDef.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include "Engine/Window/Window.h"



//----------------------------------------------------------------------------------------------------------------------
static constexpr char const* MAIN_MENU_FONT_NAME = "Data/Fonts/Gypsy.fnt";
const char* s_abilityDefsFilePath = "Data/Definitions/AbilityDefs.xml";
const char* s_attributeDefsFilePath = "Data/Definitions/AttributeDefs.xml";



//----------------------------------------------------------------------------------------------------------------------
RunState::RunState()
{
	m_name = "RunState";
}



//----------------------------------------------------------------------------------------------------------------------
void SetupJourney(RunData& runData)
{
	runData.m_mode = GameMode::Journey;

	// Todo: make a file for journey

	// Forest Biome first
	runData.m_missionGenData[0] = { "forest", "simple"};
	runData.m_missionGenData[1] = { "forest", "open" };
	runData.m_missionGenData[2] = { "forest", "hatch" };

	// Then Desert
	runData.m_missionGenData[3] = { "desert", "simple" };
	runData.m_missionGenData[4] = { "desert", "open" };
	runData.m_missionGenData[5] = { "desert", "hatch" };

	// Then River
	runData.m_missionGenData[6] = { "river", "simple" };
	runData.m_missionGenData[7] = { "river", "double" };
	runData.m_missionGenData[8] = { "river", "hatch" };
}



//----------------------------------------------------------------------------------------------------------------------
void SetupEndless(RunData& runData)
{
	MapGeneratorDef const* mapGeneratorDef = MapGeneratorDef::GetRandom(runData.m_seed);
	ASSERT_OR_DIE(mapGeneratorDef != nullptr, "SetupEndless() - No MapGeneratorDefs available for endless mode.");

	runData.m_mode = GameMode::Endless;
	runData.m_missionGenData[0] = { "forest", "endless" };
}



//----------------------------------------------------------------------------------------------------------------------
void RunState::Enter(NamedProperties const& props)
{
	GameState::Enter(props);

	AttributeDef::LoadFromXML(s_attributeDefsFilePath);
	AbilityDef::LoadFromXML(s_abilityDefsFilePath);
	FlavorDef::LoadFromXML();
	TileDef::LoadFromXML();
	BiomeDef::LoadFromXML();
	MapGeneratorDef::LoadFromXML();
	EnemyAffixDef::LoadFromXML();

	Name mode = props.Get<Name>("mode", Name::Invalid);

	g_eventSystem->SubscribeMethod("MissionOver", this, &RunState::MissionOver);

	m_untexturedVerts = g_renderer->MakeVertexBuffer<Vertex_PCU>();
	m_textVerts = g_renderer->MakeVertexBuffer<Vertex_PCU>();

	IntVec2 windowDims = g_window->GetActualWindowResolution();
	m_camera.SetOrthoDims2D(Vec2(windowDims));

	VertexBuffer& untexturedVBO = *g_renderer->GetVertexBuffer(m_untexturedVerts);

	VertexUtils::AddVertsForAABB2(untexturedVBO, m_camera.GetOrthoBounds2D(), Rgba8::DarkGray);

	m_fontID = g_assetManager->LoadSynchronous<Font>(MAIN_MENU_FONT_NAME);
	Font const* font = g_assetManager->Get<Font>(m_fontID);
	ASSERT_OR_DIE(font != nullptr, StringUtils::StringF("Failed to load %s for RunState!", MAIN_MENU_FONT_NAME));

	m_runData.m_runModifierPool.LoadFromXml("Data/Definitions/RunModifierPool.xml");

	// A seed can be passed in (e.g. the main menu's StartSeeded console commands) to replay the same run
	if (props.Contains("seed"))
	{
		m_runData.m_seed = props.Get<uint32_t>("seed", 0);
	}
	else
	{
		m_runData.m_seed = g_rng->Rand();
	}

	if (mode == "Endless")
	{
		SetupEndless(m_runData);
	}
	else // Journey
	{
		SetupJourney(m_runData);
	}

	m_runData.InitAttributes();

	NamedProperties transitionProps;
	transitionProps.Set<Name>("state", "TowerDefense");
	transitionProps.Set<RunData*>("runData", &m_runData);
	g_eventSystem->FireEvent("PushState", transitionProps);
}



//----------------------------------------------------------------------------------------------------------------------
void RunState::Exit(NamedProperties const& props)
{
	EnemyAffixDef::Shutdown();
	MapGeneratorDef::Shutdown();
	BiomeDef::Shutdown();
	TileDef::Shutdown();
	FlavorDef::Shutdown();
	AbilityDef::Shutdown();
	AttributeDef::Shutdown();

	g_eventSystem->UnsubscribeMethod("MissionOver", this, &RunState::MissionOver);

	g_renderer->ReleaseVertexBuffer(m_untexturedVerts);
	g_renderer->ReleaseVertexBuffer(m_textVerts);
	g_assetManager->Release(m_fontID);

	m_runData.Shutdown();

	GameState::Exit(props);
}



//----------------------------------------------------------------------------------------------------------------------
void RunState::Update(float)
{
}



//----------------------------------------------------------------------------------------------------------------------
void RunState::Render() const
{
	// No longer renders right now, we skip straight to the next mission

	VertexBuffer& textVBO = *g_renderer->GetVertexBuffer(m_textVerts);
	textVBO.ClearVerts();

	Font const* font = g_assetManager->Get<Font>(m_fontID);
	if (font)
	{
		AABB2 cameraBounds = m_camera.GetOrthoBounds2D();
		font->AddVertsForAlignedText2D(textVBO, cameraBounds.GetCenter(), Vec2::ZeroVector, 100.f, "Run State", Rgba8::AliceBlue);
		std::string instructionText = StringUtils::StringF("Press Space to Start Mission %i\nPress ESC to return to Main Menu", m_runData.m_missionIndex + 1);
		font->AddVertsForAlignedText2D(textVBO, cameraBounds.GetBottomCenter() + Vec2(0.f, 50.f), Vec2(0.f, 1.f), 50.f, instructionText, Rgba8::Yellow);
	}

	g_renderer->BeginCameraAndWindow(&m_camera, g_window);

	g_renderer->BindTexture();
	g_renderer->BindShader();
	g_renderer->DrawVertexBuffer(m_untexturedVerts);

	if (font)
	{
		font->SetRendererState(*g_renderer);
		g_renderer->DrawVertexBuffer(m_textVerts);
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool RunState::MissionOver(NamedProperties&)
{
	float health = m_runData.GetFloatAttribute(AttributeNames::Health, 0.f);
	if (health <= 0.f)
	{
		NamedProperties popStateProps;
		popStateProps.Set<Name>("state", "MainMenu");
		popStateProps.Set<bool>("wipe", true);
		g_eventSystem->FireEvent("ChangeState", popStateProps);
	}
	else
	{
		m_runData.m_missionIndex++;
		if (m_runData.m_missionIndex == StaticGameSettings::s_numMissionsForVictory || m_runData.m_missionGenData[m_runData.m_missionIndex].m_mapName == Name::Invalid)
		{
			NamedProperties changeStateProps;
			changeStateProps.Set<Name>("state", "GameOver");
			g_eventSystem->FireEvent("ChangeState", changeStateProps);
		}
		else
		{
			NamedProperties popStateProps;
			popStateProps.Set<Name>("state", "RunState");
			g_eventSystem->FireEvent("PopState", popStateProps);

			NamedProperties transitionProps;
			transitionProps.Set<Name>("state", "TowerDefense");
			transitionProps.Set<RunData*>("runData", &m_runData);
			g_eventSystem->FireEvent("PushState", transitionProps);
		}
	}

	return false;
}