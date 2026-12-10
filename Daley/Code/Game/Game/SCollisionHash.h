// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
class SCollisionHash : public System
{
public:

    SCollisionHash(Name name = "CollisionHash", Rgba8 const& debugTint = Rgba8::LightRed) : System(name, debugTint) {};
    virtual void Startup() override;
    virtual void Run(SystemContext const& context) const override;
	virtual void PostRun(SystemContext const& context) const override;
};
