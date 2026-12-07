// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



class SCWaves;
struct LevelWaveGenDef;
struct NamedProperties;
struct RunData;
struct Wave;



//----------------------------------------------------------------------------------------------------------------------
class SWaveSpawner : public System
{
public:

    SWaveSpawner(Name name = "WaveSpawner", Rgba8 const& debugTint = Rgba8::LightYellow) : System(name, debugTint) {};
    void Startup() override;
    void Shutdown() const override;
    void Run(SystemContext const& context) const override;

public:

    static bool StartWaves(NamedProperties& args);
    static bool StopWaves(NamedProperties& args);
    static bool GenerateWaves(NamedProperties& args);
	static bool StressTest(NamedProperties& args);

public:

    static void StartWave(SCWaves& waves, Wave& wave);
	static void GenerateWaves(SCWaves& waves, LevelWaveGenDef const& def, RunData const& runData, uint32_t seed, int numWaves);
    static void GenerateEndlessWaves(SCWaves& waves, RunData const& runData, uint32_t seed);
};
