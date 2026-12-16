// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
class SFloatingText : public System
{
public:

    SFloatingText(Name name = "FloatingText", Rgba8 const& debugTint = Rgba8::Red) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
    void Shutdown() const override;

    // Dev console: outlined text in the middle of the screen, for testing how the font draws
    static bool SpawnFloatingText(NamedProperties& args);
};
