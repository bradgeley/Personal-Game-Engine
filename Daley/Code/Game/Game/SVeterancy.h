// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
// Adds the exp queued in SCVeterancy this frame to each tower's CAbility, and levels them up. Runs after SAbility, where
// towers attack. See TowerVeterancy.h.
//
class SVeterancy : public System
{
public:

    SVeterancy(Name name = "Veterancy", Rgba8 const& debugTint = Rgba8::Gold) : System(name, debugTint) {};
    virtual void Startup() override;
    virtual void Run(SystemContext const& context) const override;
    virtual void Shutdown() const override;

	static bool AddTowerExperience(NamedProperties& args);
};
