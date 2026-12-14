// Bradley Christensen - 2022-2026
#pragma once
#include "RenderDepth.h"
#include "Engine/Renderer/Rgba8.h"
#include "Engine/Math/Vec2.h"

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
enum class RenderFlags : uint8_t
{
	RotateSprite    = 1 << 0, // if true, render the sprite rotated to orientation, if false, do not rotate
	IsInCameraView  = 1 << 1, // True if the entity is in camera view this frame, according to size and location.
	IsHidden        = 1 << 2, // If true, do not render at all
};



//----------------------------------------------------------------------------------------------------------------------
struct CRender
{
public:

    CRender() = default;
    explicit CRender(void const* xmlElement);

    // Defined here so they can be inlined: they run for every rendered entity every frame
    inline Vec2 GetRenderPosition() const       { return m_pos + (m_renderOffset * m_renderRadius); }
    inline float GetRenderOrientation() const   { return GetRotateSprite() ? m_orientation : 0.f; }
    inline float GetRenderDepth() const         { return RenderDepth::GetDepthForRow(m_renderLayer, m_depthRow); }

    inline bool GetRotateSprite() const         { return (m_renderFlags & static_cast<uint8_t>(RenderFlags::RotateSprite)) != 0; }
	inline bool GetIsInCameraView() const       { return !GetIsHidden() && (m_renderFlags & static_cast<uint8_t>(RenderFlags::IsInCameraView)) != 0; }
	inline bool GetIsHidden() const             { return (m_renderFlags & static_cast<uint8_t>(RenderFlags::IsHidden)) != 0; }

    void SetRotateSprite(bool rotate);
	void SetIsInCameraView(bool isInView);
	void SetIsHidden(bool isHidden);

    void Serialize(BinaryArchive& archive);

public:
    
	uint8_t m_renderFlags           = 0;
    RenderLayer m_renderLayer       = RenderLayer::Unit;
    int16_t m_depthRow              = RenderDepth::s_invalidRow; // Tile row m_pos is in, set by SCopyTransform. Not saved.
    Vec2 m_pos                      = Vec2::ZeroVector;
    Vec2 m_renderOffset			    = Vec2::ZeroVector;
    float m_orientation             = 0.f;
    float m_renderRadius            = 0.5f;
    Rgba8 m_tint                    = Rgba8::White;
    Rgba8 m_outlineTint             = Rgba8::TransparentWhite;
    Rgba8 m_baseTint                = Rgba8::White;
    Rgba8 m_baseOutlineTint         = Rgba8::TransparentWhite; // m_outlineTint goes back to this when status effects (e.g. vulnerability) wear off
};
