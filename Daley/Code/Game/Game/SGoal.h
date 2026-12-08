// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/EntityID.h"
#include "Engine/ECS/System.h"



struct CTags;
struct RunData;
struct SCEntityFactory;



//----------------------------------------------------------------------------------------------------------------------
class SGoal : public System
{
public:

    SGoal(Name name = "Goal", Rgba8 const& debugTint = Rgba8::White) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;

    static float GetDamageToPlayerByTags(CTags const& tags);

private:

    static void HandleEnemyInGoal(SystemContext const& context, EntityID enemy, bool godMode, SCEntityFactory& entityFactory, RunData& runData);
};
