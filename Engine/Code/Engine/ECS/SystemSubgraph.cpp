// Bradley Christensen - 2022-2026
#include "SystemSubgraph.h"
#include "Config.h"
#include "System.h"
#include "Engine/Math/MathUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SystemSubgraph::Startup() const
{
    for (auto& system : m_systems)
    {
        system->Startup();
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SystemSubgraph::Shutdown() const
{
    for (int i = (int) m_systems.size() - 1; i >= 0; --i)
    {
        m_systems[i]->Shutdown();
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SystemSubgraph::Cleanup()
{
    for (auto& system : m_systems)
    {
        delete system;
        system = nullptr;
    }
    m_systems.clear();
}



//----------------------------------------------------------------------------------------------------------------------
float SystemSubgraph::GetTimeStepFraction() const
{
    if (m_timeStep < SYSTEM_MIN_TIME_STEP)
    {
        return 1.f;
    }
    return MathUtils::Clamp01F(m_accumulatedTime / m_timeStep);
}
