// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
// Toppings drawn over towers and the projectiles they shoot. Only queues up the sprites, SRenderEntities draws them.
//
class SRenderToppings : public System
{
public:

    SRenderToppings(Name name = "RenderToppings", Rgba8 const& debugTint = Rgba8::Violet) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
    void Shutdown() const override;
};
