// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
// Applies the area damage gathered in SCAreaDamage this frame (by projectiles, puddles and abilities), then clears it.
// Runs after every source has added to it, and before SHealth checks for deaths.
//
class SAreaDamage : public System
{
public:

    SAreaDamage(Name name = "AreaDamage", Rgba8 const& debugTint = Rgba8::Orange) : System(name, debugTint) {};
    virtual void Startup() override;
    virtual void Run(SystemContext const& context) const override;
};
