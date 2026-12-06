// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
class SCollisionHash : public System
{
public:

    SCollisionHash(Name name = "CollisionHash", Rgba8 const& debugTint = Rgba8::Maroon) : System(name, debugTint) {};
    virtual void Startup() override;
	void PreRun(SystemContext const& context) const override;
    virtual void Run(SystemContext const& context) const override;
	void PostRun(SystemContext const& context) const override;
};
