// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"

struct CAnimation;
struct CDeath;



//----------------------------------------------------------------------------------------------------------------------
class SDeath : public System
{
public:

    SDeath(Name name = "Death", Rgba8 const& debugTint = Rgba8::LightGray) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;

    static void PlayDeathAnimation(CAnimation& animation, CDeath const& death); // Does nothing if it doesn't have one
};
