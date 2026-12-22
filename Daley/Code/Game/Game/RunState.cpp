// Bradley Christensen - 2022-2026
#include "RunState.h"
#include "AbilityDef.h"
#include "AttributeDef.h"
#include "BiomeDef.h"
#include "CommonNames.h"
#include "EnemyAffixDef.h"
#include "HealthBarIconDef.h"
#include "FlavorDef.h"
#include "RunDef.h"
#include "SaveGame.h"
#include "TileDef.h"
#include "ToppingDef.h"
#include "MapGeneratorDef.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include "Engine/Window/Window.h"
#include <memory>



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
void RunState::Enter(NamedProperties const& props)
{
	GameState::Enter(props);

	AttributeDef::LoadFromXML(s_attributeDefsFilePath);
	AbilityDef::LoadFromXML(s_abilityDefsFilePath);
	FlavorDef::LoadFromXML();
	ToppingDef::LoadFromXML();
	TileDef::LoadFromXML();
	BiomeDef::LoadFromXML();
	MapGeneratorDef::LoadFromXML();
	EnemyAffixDef::LoadFromXML();
	HealthBarIconDef::LoadFromXML();
	RunDef::LoadFromXML();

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

	NamedProperties transitionProps;

	std::shared_ptr<BinaryArchive> saveArchive = props.Get<std::shared_ptr<BinaryArchive>>("saveArchive", nullptr);
	if (saveArchive)
	{
		SaveGame::SerializeRun(*saveArchive, m_runData);
		if (saveArchive->HasError())
		{
			DevConsoleUtils::LogError("Load failed: %s", saveArchive->GetError().c_str());
			RequestStateChange("MainMenu", true);
			return;
		}
		transitionProps.Set<std::shared_ptr<BinaryArchive>>("saveArchive", saveArchive); // TowerDefenseState loads the rest
	}
	else if (!InitNewRun(props))
	{
		RequestStateChange("MainMenu", true);
		return;
	}

	transitionProps.Set<Name>("state", "TowerDefense");
	transitionProps.Set<RunData*>("runData", &m_runData);
	g_eventSystem->FireEvent("PushState", transitionProps);
}



//----------------------------------------------------------------------------------------------------------------------
// The StartSeededMap console command picks the biome and map, for the run's one endless mission. False if either name
// is wrong.
//
static bool ApplyForcedMap(RunData& runData, NamedProperties const& props)
{
	if (!props.Contains("biome") && !props.Contains("map"))
	{
		return true;
	}

	Name biomeName = props.Get<Name>("biome", Name::Invalid);
	if (BiomeDef::GetBiomeDef(biomeName) == nullptr)
	{
		DevConsoleUtils::LogError("No biome named %s in BiomeDefs.xml", biomeName.ToCStr());
		return false;
	}

	Name mapName = props.Get<Name>("map", Name::Invalid);
	if (MapGeneratorDef::GetMapGeneratorDef(mapName) == nullptr)
	{
		DevConsoleUtils::LogError("No map named %s in MapGeneratorDefs.xml", mapName.ToCStr());
		return false;
	}

	MissionGenData& mission = runData.m_missionGenData.front();
	mission.m_biomeName = biomeName;
	mission.m_mapName = mapName;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool RunState::InitNewRun(NamedProperties const& props)
{
	// A seed can be passed in (e.g. the main menu's StartSeeded console commands) to replay the same run
	if (props.Contains("seed"))
	{
		m_runData.m_seed = props.Get<uint32_t>("seed", 0);
	}
	else
	{
		m_runData.m_seed = g_rng->Rand();
	}

	Name mode = props.Get<Name>("mode", "Journey");
	RunDef const* runDef = RunDef::GetRunDef(mode);
	ASSERT_OR_DIE(runDef != nullptr, StringUtils::StringF("No RunDef named %s in RunDefs.xml", mode.ToCStr()));
	m_runData.m_mode = runDef->m_mode;
	m_runData.m_missionGenData = runDef->GenerateMissions(m_runData.m_seed);
	if (!ApplyForcedMap(m_runData, props))
	{
		return false;
	}

	m_runData.InitAttributes();
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void RunState::Exit(NamedProperties const& props)
{
	RunDef::Shutdown();
	HealthBarIconDef::Shutdown();
	EnemyAffixDef::Shutdown();
	MapGeneratorDef::Shutdown();
	BiomeDef::Shutdown();
	TileDef::Shutdown();
	ToppingDef::Shutdown();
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
		if (m_runData.m_missionIndex >= static_cast<int>(m_runData.m_missionGenData.size()))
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