// Bradley Christensen - 2022-2026
#include "Engine.h"
#include "EngineSubsystem.h"
#include "Engine/Core/CrashLog.h"
#include "Engine/Core/NameTable.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Performance/PerformanceDebugWindow.h"
#include "Engine/Time/Clock.h"
#include "Engine/Time/Time.h"

#include "Game/Framework/EngineBuildPreferences.h"



//----------------------------------------------------------------------------------------------------------------------
// THE Engine
//
Engine* g_engine = nullptr;



//----------------------------------------------------------------------------------------------------------------------
static PerfFrameData s_frameData;



//----------------------------------------------------------------------------------------------------------------------
Engine::Engine()
{
    m_engineClock = new Clock();
    g_rng = new RandomNumberGenerator();
}



//----------------------------------------------------------------------------------------------------------------------
Engine::~Engine()
{
    delete m_engineClock;
    m_engineClock = nullptr;
    NameTable::Get().Shutdown();
    g_engine = nullptr;
    delete g_rng;
    g_rng = nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void Engine::Startup()
{
    if (m_isActive)
    {
        return;
    }

    // Before any subsystem starts, so crashes creating the window/device/swap chain get logged too
    CrashLog::Install();

    for (EngineSubsystem*& subsystem : m_subsystems)
    {
        if (subsystem)
        {
            subsystem->Startup();
        }
    }

    m_isActive = true;
}



//----------------------------------------------------------------------------------------------------------------------
void Engine::BeginFrame()
{
    m_engineClock->Update();

    #if defined(PERF_WINDOW_DISPLAY_ENGINE_SECTION)
        PerfWindowScopedTimer scopedTimer("Engine","BeginFrame");
    #endif

    for (EngineSubsystem*& subsystem : m_subsystems)
    {
        if (subsystem && subsystem->IsEnabled())
        {
            subsystem->BeginFrame();
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Engine::Update()
{
    double deltaSeconds = m_engineClock->GetDeltaSeconds();

    #if defined(PERF_WINDOW_DISPLAY_ENGINE_SECTION)
        PerfWindowScopedTimer scopedTimer("Engine", "Update");
    #endif

    for (EngineSubsystem*& subsystem : m_subsystems)
    {
        if (subsystem && subsystem->IsEnabled())
        {
            subsystem->Update(static_cast<float>(deltaSeconds));
        }
    } 
}



//----------------------------------------------------------------------------------------------------------------------
void Engine::Render() const
{
    #if defined(PERF_WINDOW_DISPLAY_ENGINE_SECTION)
        PerfWindowScopedTimer scopedTimer("Engine", "Render");
    #endif

    for (int i = (int) m_subsystems.size() - 1; i >= 0; --i)
    {
        EngineSubsystem* const& subsystem = m_subsystems[i];
        if (subsystem && subsystem->IsEnabled())
        {
            subsystem->Render();
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Engine::EndFrame()
{
    #if defined(PERF_WINDOW_DISPLAY_ENGINE_SECTION)
        PerfWindowScopedTimer scopedTimer("Engine", "EndFrame");
    #endif

    for (int i = (int) m_subsystems.size() - 1; i >= 0; --i)
    {
        EngineSubsystem*& subsystem = m_subsystems[i];
        if (subsystem && subsystem->IsEnabled())
        {
            subsystem->EndFrame();
        }
    }

    s_frameData.m_engineFrameEndTime = Time::GetCurrentTimeSeconds();
    ++s_frameData.m_frameNumber;

    if (g_performanceDebugWindow)
    {
        g_performanceDebugWindow->UpdateFrameData(s_frameData);
        g_performanceDebugWindow->EngineFrameCompleted();
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Engine::Shutdown()
{
    m_isActive = false;

    for (int i = (int) m_subsystems.size() - 1; i >= 0; --i)
    {
        EngineSubsystem*& subsystem = m_subsystems[i];
        if (subsystem)
        {
            subsystem->SetEnabled(false);
            subsystem->Shutdown();
            delete subsystem;
            subsystem = nullptr;
        }
    }
    m_subsystems.clear();

    CrashLog::Uninstall();
}



//----------------------------------------------------------------------------------------------------------------------
void Engine::RegisterSubsystem(EngineSubsystem* system)
{
    if (m_isActive)
    {
        return;
    }

    m_subsystems.push_back(system);
}



//----------------------------------------------------------------------------------------------------------------------
bool Engine::GetIsActive() const
{
	return m_isActive;
}



//----------------------------------------------------------------------------------------------------------------------
Clock* Engine::GetEngineClock() const
{
    return m_engineClock;
}
