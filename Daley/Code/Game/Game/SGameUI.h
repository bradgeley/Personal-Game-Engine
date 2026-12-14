// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
// Builds the UI for this frame. Has to run before SInput, which needs to know what was clicked and where the UI is.
//
class SGameUI : public System
{
public:

    SGameUI(Name name = "GameUI", Rgba8 const& debugTint = Rgba8::Cerulean) : System(name, debugTint) {};
    void Startup() override;
    void Shutdown() const override;
    void Run(SystemContext const& context) const override;
};
