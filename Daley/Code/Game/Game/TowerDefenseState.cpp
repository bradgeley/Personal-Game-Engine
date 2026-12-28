// Bradley Christensen - 2022-2026
#include "TowerDefenseState.h"
#include "AllComponents.h"
#include "AllSystems.h"
#include "CommonNames.h"
#include "GameCommon.h"
#include "SCRunData.h"
#include "SCAreaDamage.h"
#include "SCVeterancy.h"
#include "UserSettings.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Audio/AudioSystem.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsole.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Time/Clock.h"
#include "Engine/Window/Window.h"
#include <memory>



//----------------------------------------------------------------------------------------------------------------------
TowerDefenseState::TowerDefenseState()
{
	m_name = "TowerDefense";
}



//----------------------------------------------------------------------------------------------------------------------
void TowerDefenseState::Enter(NamedProperties const& props)
{
    GameState::Enter(props);

	m_deletedSaveAfterDefeat = false;

	DevConsoleUtils::AddDevConsoleCommand("Win", &TowerDefenseState::Win);
	DevConsoleUtils::AddDevConsoleCommand("Lose", &TowerDefenseState::Lose);
	DevConsoleUtils::AddDevConsoleCommand("Restart", &TowerDefenseState::Restart);
	DevConsoleUtils::AddDevConsoleCommand("save", &TowerDefenseState::SaveCommand, "filepath", DevConsoleArgType::String);
	DevConsoleUtils::AddDevConsoleCommand("load", &SaveGame::LoadCommand, "filepath", DevConsoleArgType::String);

	// Only available in tower defense
	DevConsoleUtils::AddCommandInfo("TimeDilation", "t", DevConsoleArgType::Float);
	g_eventSystem->SubscribeMethod("TimeDilation", this, &TowerDefenseState::TimeDilation);

    StartGame(props);
}



//----------------------------------------------------------------------------------------------------------------------
void TowerDefenseState::Exit(NamedProperties const& props)
{
    GameState::Exit(props);

	SaveGame::UpdateSave(true); // So the main menu can continue from it

	DevConsoleUtils::RemoveDevConsoleCommand("Win", &TowerDefenseState::Win);
	DevConsoleUtils::RemoveDevConsoleCommand("Lose", &TowerDefenseState::Lose);
	DevConsoleUtils::RemoveDevConsoleCommand("Restart", &TowerDefenseState::Restart);
	DevConsoleUtils::RemoveDevConsoleCommand("save", &TowerDefenseState::SaveCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("load", &SaveGame::LoadCommand);

	g_devConsole->RemoveDevConsoleCommandInfo("TimeDilation");
	g_eventSystem->UnsubscribeMethod("TimeDilation", this, &TowerDefenseState::TimeDilation);

    ShutdownGame();
}



//----------------------------------------------------------------------------------------------------------------------
bool TowerDefenseState::TimeDilation(NamedProperties& args)
{
    float currentTimeDilation = m_clock->GetLocalTimeDilationF();
    float timeDilation = 1.f;
    timeDilation = args.Get("t", timeDilation);
    if (currentTimeDilation != timeDilation)
    {
        m_clock->SetLocalTimeDilation(timeDilation);
        g_devConsole->LogSuccess("time dilation successfully changed");
    }
    else
    {
        g_devConsole->LogWarning("time dilation unchanged");
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
void TowerDefenseState::Update(float realDeltaSeconds)
{
    float deltaSeconds = m_clock->GetDeltaSecondsF();

	if (IsMissionOver())
	{
        deltaSeconds = 0.f; // run paused if game is over due to loss
	}

	bool const isPauseMenuOpen = g_ecs->GetSingleton<SCUserInterface>().m_isPauseMenuOpen;
	int const advanceFrameKey = g_userSettings.m_keyBindings.GetKey(GameAction::AdvanceFrame);
    if (deltaSeconds == 0.f && !isPauseMenuOpen && g_input->WasKeyJustPressed(advanceFrameKey))
    {
		deltaSeconds = 0.0166f; // force a single frame update while paused
    }

    g_ecs->RunFrame(deltaSeconds);

    DeleteSaveAfterDefeat();
    UpdateAutoSave(realDeltaSeconds);
    HandleSaveRequest();
    UpdateSaveMessage();
    ApplyChangedSettings();
}



//----------------------------------------------------------------------------------------------------------------------
bool TowerDefenseState::IsMissionOver() const
{
	RunData const& runData = *g_ecs->GetSingleton<SCRunData>().m_data;
	return runData.GetHealth() <= 0.f || g_ecs->GetSingleton<SCWaves>().m_wavesFinished;
}



//----------------------------------------------------------------------------------------------------------------------
// As soon as the run is lost, so it can't be continued from the main menu, even if the game is closed on the defeat
// screen. Nothing saves once the mission is over, so it stays gone.
//
void TowerDefenseState::DeleteSaveAfterDefeat()
{
	RunData const& runData = *g_ecs->GetSingleton<SCRunData>().m_data;
	if (runData.GetHealth() > 0.f)
	{
		m_deletedSaveAfterDefeat = false; // The Restart console command can bring it back
		return;
	}
	if (m_deletedSaveAfterDefeat)
	{
		return;
	}

	SaveGame::DeleteSave(SaveGame::s_defaultFilepath);
	m_deletedSaveAfterDefeat = true;
}



//----------------------------------------------------------------------------------------------------------------------
// Checks whether the game paused this frame, so it doesn't matter what paused it
//
void TowerDefenseState::UpdateAutoSave(float deltaSeconds)
{
	bool isPaused = IsPaused();
	bool didJustPause = isPaused && !m_wasPausedLastFrame;
	m_wasPausedLastFrame = isPaused;

	if (!g_userSettings.m_isAutoSaveOn || IsMissionOver())
	{
		return;
	}

	if (!isPaused)
	{
		m_secondsUntilAutoSave -= deltaSeconds;
	}

	if (didJustPause || m_secondsUntilAutoSave <= 0.f)
	{
		g_ecs->GetSingleton<SCGameState>().m_requestedSaveFilepath = SaveGame::s_defaultFilepath;
		m_secondsUntilAutoSave = SaveGame::s_secondsBetweenAutoSaves;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void ShowHudMessage(std::string const& message, Rgba8 const& tint)
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	scRenderer.m_hudMessage = message;
	scRenderer.m_hudMessageTint = tint;
	scRenderer.m_hudMessageSecondsRemaining = 2.5f;
}



//----------------------------------------------------------------------------------------------------------------------
// Between frames, when no systems are running and everything in the world is consistent
//
void TowerDefenseState::HandleSaveRequest()
{
	SCGameState& scGameState = g_ecs->GetSingleton<SCGameState>();
	if (scGameState.m_requestedSaveFilepath.empty())
	{
		return;
	}

	std::string filepath = scGameState.m_requestedSaveFilepath;
	scGameState.m_requestedSaveFilepath.clear();

	if (IsMissionOver())
	{
		DevConsoleUtils::LogError("Save: the mission is already over");
		ShowHudMessage("Can't save, the mission is over", Rgba8::Red);
		return;
	}

	if (!SaveGame::StartSave(filepath, *g_ecs))
	{
		ShowHudMessage("Could not save the game", Rgba8::Red);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The file is written on another thread, so this is usually a frame or two after the save was requested
//
void TowerDefenseState::UpdateSaveMessage()
{
	SaveFileStatus status = SaveGame::UpdateSave(false);
	if (status == SaveFileStatus::Succeeded)
	{
		ShowHudMessage("Game saved", Rgba8::White);
	}
	else if (status == SaveFileStatus::Failed)
	{
		ShowHudMessage("Could not save the game", Rgba8::Red);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// From the pause menu. See SCUserInterface::m_changedSettings for why it waits until now
//
void TowerDefenseState::ApplyChangedSettings()
{
	SCUserInterface& userInterface = g_ecs->GetSingleton<SCUserInterface>();
	if (userInterface.m_changedSettings.has_value())
	{
		g_userSettings = userInterface.m_changedSettings.value();
		g_userSettings.Apply();
		userInterface.m_changedSettings.reset();
	}
}



//----------------------------------------------------------------------------------------------------------------------
void TowerDefenseState::Render() const
{
	// Empty, rendering happens in ECS systems
}
 


//----------------------------------------------------------------------------------------------------------------------
void TowerDefenseState::StartGame(NamedProperties const& inProps)
{
    ConfigureECS();

    // Seed the run
	SCRunData& scRunData = g_ecs->GetSingleton<SCRunData>();
    scRunData.m_data = inProps.Get<RunData*>("runData", nullptr);

	std::shared_ptr<BinaryArchive> saveArchive = inProps.Get<std::shared_ptr<BinaryArchive>>("saveArchive", nullptr);
	if (saveArchive)
	{
		StartSavedGame(*saveArchive);
		return;
	}

	RunData& runData = *scRunData.m_data;
    runData.PrepareForMissionStart();

	int numWaves = StaticGameSettings::s_numWavesInFirstMission + runData.m_missionIndex * StaticGameSettings::s_numWavesIncreasePerMission;
    uint32_t seed = runData.m_seed + static_cast<uint32_t>(runData.m_missionIndex);

	MissionGenData const& currentMissionGenData = scRunData.m_data->m_missionGenData[runData.m_missionIndex];
	Name biomeName = currentMissionGenData.m_biomeName;

    g_ecs->Startup();

    NamedProperties props;
    props.Set<uint32_t>("seed", seed);
	props.Set<int>("numWaves", numWaves);
	props.Set<GameMode>("mode", runData.m_mode);
	props.Set<Name>("biomeName", biomeName);

	g_eventSystem->FireEvent("GenerateWaves", props);

	g_eventSystem->FireEvent("StartWaves", props);

	g_eventSystem->FireEvent("TogglePaused", props);
}



//----------------------------------------------------------------------------------------------------------------------
// RunState already loaded the RunData. Skips everything that only happens at the start of a mission, since what it
// changed is in the save.
//
void TowerDefenseState::StartSavedGame(BinaryArchive& saveArchive)
{
	g_ecs->Startup(); // Generates the mission's map too, which gets replaced

	SaveGame::SerializeMission(saveArchive, *g_ecs);
	if (saveArchive.HasError())
	{
		DevConsoleUtils::LogError("Load failed: %s", saveArchive.GetError().c_str());
		RequestStateChange("MainMenu", true);
		return;
	}

#if defined(_DEBUG)
	SaveGame::VerifyLoadedSave(saveArchive, *g_ecs);
#endif

	if (!IsPaused())
	{
		TogglePaused();
	}
}



//----------------------------------------------------------------------------------------------------------------------
void TowerDefenseState::ShutdownGame()
{
    g_ecs->Shutdown();

    delete g_ecs;
    g_ecs = nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void TowerDefenseState::ConfigureECS()
{
    AdminSystemConfig ecsConfig;
    ecsConfig.m_maxDeltaSeconds = 1.f;
    ecsConfig.m_enableMultithreading = true;
    ecsConfig.m_autoMultithreadingEntityThreshold = 1;
    ecsConfig.m_systemSplittingEntityThreshold = 1;
    g_ecs = new AdminSystem(ecsConfig);

    //----------------------------------------------------------------------------------------------------------------------
    // COMPONENTS
    // 

    // Array components
    g_ecs->RegisterComponentArray<CAIController>();
    g_ecs->RegisterComponentArray<CAnimation>();
    g_ecs->RegisterComponentArray<CCollision>();
    g_ecs->RegisterComponentArray<CPuddle>();
    g_ecs->RegisterComponentArray<CDeath>();
    g_ecs->RegisterComponentArray<CEnemy>();
    g_ecs->RegisterComponentArray<CTower>();
    g_ecs->RegisterComponentArray<CHealth>();
    g_ecs->RegisterComponentArray<CLifetime>();
    g_ecs->RegisterComponentArray<CMovement>();
    g_ecs->RegisterComponentArray<CRender>();
    g_ecs->RegisterComponentArray<CTags>();
    g_ecs->RegisterComponentArray<CTime>();
    g_ecs->RegisterComponentArray<CTransform>();
    g_ecs->RegisterComponentArray<CEntityName>();

    // Map Components
    g_ecs->RegisterComponentMap<CAbility>();
    g_ecs->RegisterComponentMap<CPlaceable>();

    // Pool Components
    g_ecs->RegisterComponentPool<CProjectile>(); // Thousands added and removed per second, so no per-add allocation

    // Singleton components
    g_ecs->RegisterComponentSingleton<SCCamera>();
    g_ecs->RegisterComponentSingleton<SCCollision>();
    g_ecs->RegisterComponentSingleton<SCCombatText>();
    g_ecs->RegisterComponentSingleton<SCDebug>();
    g_ecs->RegisterComponentSingleton<SCEntityFactory>();
    g_ecs->RegisterComponentSingleton<SCFloatingText>();
    g_ecs->RegisterComponentSingleton<SCFlowField>();
    g_ecs->RegisterComponentSingleton<SCGameState>();
    g_ecs->RegisterComponentSingleton<SCRunData>();
    g_ecs->RegisterComponentSingleton<SCLighting>();
    g_ecs->RegisterComponentSingleton<SCAreaDamage>();
    g_ecs->RegisterComponentSingleton<SCVeterancy>();
    g_ecs->RegisterComponentSingleton<SCTime>();
    g_ecs->RegisterComponentSingleton<SCUserInterface>();
    g_ecs->RegisterComponentSingleton<SCWorld>();
    g_ecs->RegisterComponentSingleton<SCWaves>();

    // Engine Proxies
    g_ecs->RegisterComponentSingleton<SCAssetManager>();
    g_ecs->RegisterComponentSingleton<SCAudioSystem>();
    g_ecs->RegisterComponentSingleton<SCEventSystem>();
    g_ecs->RegisterComponentSingleton<SCInputSystem>();
    g_ecs->RegisterComponentSingleton<SCRandomNumberGenerator>();
    g_ecs->RegisterComponentSingleton<SCRenderer>();
    g_ecs->RegisterComponentSingleton<SCWindow>();

    // Connect GameState to ECS world
    g_ecs->GetSingleton<SCGameState>().m_gameState = this;

    // Connect Engine to ECS world
    g_ecs->GetSingleton<SCAssetManager>().SetAssetManager(g_assetManager);
    g_ecs->GetSingleton<SCAudioSystem>().SetAudioSystem(g_audioSystem);
    g_ecs->GetSingleton<SCEventSystem>().SetEventSystem(g_eventSystem);
    g_ecs->GetSingleton<SCInputSystem>().SetInputSystem(g_input);
    g_ecs->GetSingleton<SCRenderer>().SetRenderer(g_renderer);
    g_ecs->GetSingleton<SCWindow>().SetWindow(g_window);
    g_ecs->GetSingleton<SCRandomNumberGenerator>().SetRNG(g_rng);

    int numRegisteredComponents = g_ecs->GetNumRegisteredComponents();
    constexpr int maxComponents = sizeof(size_t) * 8;
    DevConsoleUtils::LogWarning("Registered %i/%i components", numRegisteredComponents, maxComponents);


    //----------------------------------------------------------------------------------------------------------------------
    // SYSTEMS
    // 

    // Pre Physics
    g_ecs->RegisterSystem<SWorldTime>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SEntityTime>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SLifetime>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SWaveSpawner>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SBackgroundMusic>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SAbility>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SEntityFactory>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SGameUI>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SInput>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SDebugInput>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SWorld>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<STowerSpawner>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SFlowField>(static_cast<int>(FramePhase::PrePhysics));
    g_ecs->RegisterSystem<SAIController>(static_cast<int>(FramePhase::PrePhysics));

    // Physics
    //SystemSubgraph& physics = g_ecs->CreateOrGetSystemSubgraph((int) FramePhase::Physics);
    //physics.m_timeStep = 0.005f;
    g_ecs->RegisterSystem<SMovement>(static_cast<int>(FramePhase::Physics));
    g_ecs->RegisterSystem<SPhysics>(static_cast<int>(FramePhase::Physics));
    g_ecs->RegisterSystem<SCollisionHash>(static_cast<int>(FramePhase::Physics));
    g_ecs->RegisterSystem<SPuddle>(static_cast<int>(FramePhase::Physics));

    // Post-Physics
    g_ecs->RegisterSystem<SProjectile>(static_cast<int>(FramePhase::PostPhysics));
    g_ecs->RegisterSystem<SSoundEffects>(static_cast<int>(FramePhase::PostPhysics)); // After everything that queues sounds
    g_ecs->RegisterSystem<SAreaDamage>(static_cast<int>(FramePhase::PostPhysics));
    g_ecs->RegisterSystem<SVeterancy>(static_cast<int>(FramePhase::PostPhysics)); // After SAbility, where towers attack and earn exp
    g_ecs->RegisterSystem<SHealth>(static_cast<int>(FramePhase::PostPhysics));
    g_ecs->RegisterSystem<SCombatText>(static_cast<int>(FramePhase::PostPhysics)); // After everything that deals damage
    g_ecs->RegisterSystem<SGoal>(static_cast<int>(FramePhase::PostPhysics));
    g_ecs->RegisterSystem<SCurrency>(static_cast<int>(FramePhase::PostPhysics));
    g_ecs->RegisterSystem<SExperience>(static_cast<int>(FramePhase::PostPhysics));
    g_ecs->RegisterSystem<SRunModifier>(static_cast<int>(FramePhase::PostPhysics));

    // Render
    g_ecs->RegisterSystem<SCopyTransform>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SCamera>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SInitView>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SMovementAnimation>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SAnimation>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SLighting>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderWorld>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SVisualEffects>(static_cast<int>(FramePhase::Render));
    // Drawn back to front, same order as the layers in RenderDepth.h, so see-through things blend with what's behind them
    g_ecs->RegisterSystem<SRenderAbilities>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderPuddles>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderDiscs>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderSwirls>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderToppings>(static_cast<int>(FramePhase::Render)); // Before SRenderEntities, which draws them
    g_ecs->RegisterSystem<SRenderEntities>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderLasers>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderHealthBars>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SFloatingText>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderUI>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SRenderGameUI>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SDebugRender>(static_cast<int>(FramePhase::Render));
    g_ecs->RegisterSystem<SDebugOverlay>(static_cast<int>(FramePhase::Render));

    // Debug
    g_ecs->RegisterSystem<SDebugCommands>(static_cast<int>(FramePhase::PostRender));
    g_ecs->RegisterSystem<SSystemDebug>(static_cast<int>(FramePhase::PostRender));
    g_ecs->RegisterSystem<SDeath>(static_cast<int>(FramePhase::PostRender));
}



//----------------------------------------------------------------------------------------------------------------------
bool TowerDefenseState::Win(NamedProperties&)
{
	SCWaves& waves = g_ecs->GetSingleton<SCWaves>();
    waves.m_wavesFinished = true;
	waves.m_activeStreams.clear();

    for (auto it = g_ecs->IterateAll<CEnemy>(); it.IsValid(); ++it)
    {
		g_ecs->DestroyEntity(it.GetEntityID());
    }

    waves.m_remainingEnemies = 0;

    SCRunData const& scRunData = g_ecs->GetSingleton<SCRunData>();
    RunData& runData = *scRunData.m_data;
    if (runData.GetHealth() < 0.f)
    {
		runData.m_attributes.SetValue(AttributeNames::Health, 0.f);
    }

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool TowerDefenseState::Lose(NamedProperties&)
{
    SCRunData const& scRunData = g_ecs->GetSingleton<SCRunData>();
    RunData& runData = *scRunData.m_data;

    runData.m_attributes.SetValue(AttributeNames::Health, 0.f);

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool TowerDefenseState::SaveCommand(NamedProperties& args)
{
	SCGameState& scGameState = g_ecs->GetSingleton<SCGameState>();
	scGameState.m_requestedSaveFilepath = args.Get<std::string>("filepath", std::string(SaveGame::s_defaultFilepath));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool TowerDefenseState::Restart(NamedProperties&)
{
    SCRunData const& scRunData = g_ecs->GetSingleton<SCRunData>();
    RunData& runData = *scRunData.m_data;

	SCEntityFactory& factory = g_ecs->GetSingleton<SCEntityFactory>();

    runData.PrepareForMissionStart();

    // Maybe later we have to regenerate the whole map, if we allow player to sell Trees still since they could restart and sell all trees on map
    for (auto it = g_ecs->IterateAll<CTags>(); it.IsValid(); ++it)
    {
		CTags const& tags = *g_ecs->GetComponent<CTags>(it);
		if (tags.HasTag(CommonNames::Tower))
        {
			TowerRemovalRequest removalRequest;
			removalRequest.m_towerEntityID = it.GetEntityID();
			factory.m_towerRemovals.push_back(removalRequest);
        }
    }

    // Destroy all enemies (alive or corpses)
    for (auto it = g_ecs->IterateAll<CEnemy>(); it.IsValid(); ++it)
    {
		factory.m_entitiesToDestroy.push_back(it.GetEntityID());
    }

	SCEventSystem& scEventSystem = g_ecs->GetSingleton<SCEventSystem>();
	EventSystem const& eventSystem = *scEventSystem.GetEventSystem();
	eventSystem.FireEvent(EventNames::StartWaves);

    return false;
}
