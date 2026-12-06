// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/ECS/System.h"



struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
class SDebugCommands : public System
{
public:

    SDebugCommands(Name name = "DebugCommands", Rgba8 const& debugTint = Rgba8::Magenta) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
    void Shutdown() const override;

protected:

    static bool Goto(NamedProperties& args);
	static bool Ghost(NamedProperties& args);
	static bool GodMode(NamedProperties& args);
    static bool SetSeed(NamedProperties& args);
    static bool SlowPlayer(NamedProperties& args);
    static bool SetDebugTileDef(NamedProperties& args);
    static bool SetTimeOfDay(NamedProperties& args);
	static bool DamagePlayer(NamedProperties& args);
	static bool KillAllEnemies(NamedProperties& args);
};
