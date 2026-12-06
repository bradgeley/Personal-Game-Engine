// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/ECS/System.h"



struct NamedProperties;
enum class TimeOfDay;



//----------------------------------------------------------------------------------------------------------------------
class SLighting : public System
{
public:

    SLighting(Name name = "Lighting", Rgba8 const& debugTint = Rgba8::LightYellow) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
    void Shutdown() const override;

public:

	static bool ToggleLighting(NamedProperties& args);
};
