// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
// Turns the damage enemies took this frame into floating numbers. See SCCombatText for how they're kept readable
//
class SCombatText : public System
{
public:

    SCombatText(Name name = "CombatText", Rgba8 const& debugTint = Rgba8::Crimson) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
};
