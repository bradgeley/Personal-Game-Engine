// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
class SRenderPopupOverlay : public System
{
public:

    SRenderPopupOverlay(Name name = "RenderPopupOverlay", Rgba8 const& debugTint = Rgba8::Lavender) : System(name, debugTint) {};
    void Startup() override;
    void Shutdown() const override;
    void Run(SystemContext const& context) const override;
};
