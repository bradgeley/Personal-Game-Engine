// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
// Draws the UI that SGameUI built
//
class SRenderGameUI : public System
{
public:

    SRenderGameUI(Name name = "RenderGameUI", Rgba8 const& debugTint = Rgba8::Cerulean) : System(name, debugTint) {};
    void Startup() override;
    void Shutdown() const override;
    void Run(SystemContext const& context) const override;
};
