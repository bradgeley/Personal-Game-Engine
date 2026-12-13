// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/EntityID.h"
#include "Engine/Math/Vec2.h"

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
struct CTransform
{
    CTransform() = default;

    void Serialize(BinaryArchive& archive);
    
    Vec2 m_pos = Vec2::ZeroVector;
    float m_orientation = 0.f;
};
