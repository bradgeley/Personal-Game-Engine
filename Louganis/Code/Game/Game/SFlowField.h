// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/ECS/System.h"



struct Vec2;
struct IntVec2;
class FlowFieldChunk;
class FlowField;
class WorldCoords;
class SCWorld;



//----------------------------------------------------------------------------------------------------------------------
class SFlowField : public System
{
public:

    SFlowField(Name name = "FlowField", Rgba8 const& debugTint = Rgba8::Cyan) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
    void Shutdown() const override;
    int CreateMissingFlowFieldChunks(FlowField& flowField, SCWorld const& world, Vec2 const& anchorLocation) const;
    int DestroyStaleFlowFieldChunks(FlowField& flowField, SCWorld const& world, Vec2 const& anchorLocation) const;

private:
    
    void GenerateFlow(FlowField& flowField, SCWorld const& world, WorldCoords const& destination) const;
    void GenerateDistanceField(FlowField& flowField, SCWorld const& world) const;
    void GenerateGradient(FlowField& flowField, SCWorld const& world) const;
};
