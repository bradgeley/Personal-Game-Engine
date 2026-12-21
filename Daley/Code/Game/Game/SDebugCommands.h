// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
class SDebugCommands : public System
{
public:

    SDebugCommands(Name name = "DebugCommands", Rgba8 const& debugTint = Rgba8::Magenta) : System(name, debugTint) {};
    void Startup() override;
    void Shutdown() const override;

protected:

    static bool Spawn(NamedProperties& args);
    static bool DumpEntityDebug(NamedProperties& args);
    static bool SetDebugPlacementEntity(NamedProperties& args);
	static bool SlowAllEnemies(NamedProperties& args);
	static bool KillAll(NamedProperties& args);
	static bool DestroyAllEntities(NamedProperties& args);
	static bool God(NamedProperties& args);
	static bool UnlockAllMods(NamedProperties& args); 
	static bool Unlock(NamedProperties& args);
	static bool DumpNameTable(NamedProperties& args);
	static bool SetSeed(NamedProperties& args); // Sets the run seed and regenerates the map from it (optionally a specific map). No towers, no waves.
	static bool SetTargetPriority(NamedProperties& args); // First, Last or Rare, for every tower that uses target priority
};
