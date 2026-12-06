// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/ECS/System.h"



struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
class SPhysics : public System
{
public:

    SPhysics(Name name = "Physics", Rgba8 const& debugTint = Rgba8::MediumSlateBlue) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
    void Shutdown() const override;

protected:

    static bool DebugRenderPreventativePhysics(NamedProperties& args);
};