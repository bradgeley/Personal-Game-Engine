// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
// Draws the lasers that SRenderAbilities collected. Separate so they can be drawn after everything they go over.
//
class SRenderLasers : public System
{
public:

    SRenderLasers(Name name = "RenderLasers", Rgba8 const& debugTint = Rgba8::SlateBlue) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
};
