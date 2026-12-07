// Bradley Christensen - 2022-2026
#include "GameState.h"
#include "Engine/Core/Engine.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Time/Clock.h"



//----------------------------------------------------------------------------------------------------------------------
void GameState::Enter(NamedProperties const&)
{
    m_clock = new Clock(g_engine->GetEngineClock());

    g_eventSystem->SubscribeMethod("TogglePaused", this, &GameState::TogglePausedEvent);
}



//----------------------------------------------------------------------------------------------------------------------
void GameState::Exit(NamedProperties const&)
{
    g_eventSystem->UnsubscribeMethod("TogglePaused", this, &GameState::TogglePausedEvent);

    delete m_clock;
    m_clock = nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
bool GameState::IsPaused() const
{
    return m_clock->IsPaused();
}



//----------------------------------------------------------------------------------------------------------------------
void GameState::TogglePaused()
{
    m_clock->TogglePaused();
}



//----------------------------------------------------------------------------------------------------------------------
void GameState::Pop()
{
    NamedProperties props;
	g_eventSystem->FireEvent("PopState", props);
}



//----------------------------------------------------------------------------------------------------------------------
void GameState::RequestStateChange(Name toState, bool wipe)
{
    NamedProperties props;
    props.Set<Name>("state", toState);
    props.Set<bool>("wipe", wipe);
    g_eventSystem->FireEvent("ChangeState", props);
}



//----------------------------------------------------------------------------------------------------------------------
bool GameState::TogglePausedEvent(NamedProperties&)
{
    m_clock->TogglePaused();
    return false;
}

