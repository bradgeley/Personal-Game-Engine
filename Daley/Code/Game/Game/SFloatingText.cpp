// Bradley Christensen - 2022-2026
#include "SFloatingText.h"
#include "SCFloatingText.h"
#include "SCRenderer.h"
#include "WorldSettings.h"
#include "Engine/Assets/Font.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
void SFloatingText::Startup()
{
	m_runOnMainThread = true; // Draws
	AddWriteDependencies<SCFloatingText, SCRenderer>();


}



//----------------------------------------------------------------------------------------------------------------------
static void UpdateInstances(std::vector<FloatingTextInstance>& instances, float deltaSeconds)
{
	for (int i = (int) instances.size() - 1; i >= 0; --i)
	{
		FloatingTextInstance& instance = instances[i];

		instance.m_pos += instance.m_velocity * deltaSeconds;
		instance.m_elapsedSeconds += deltaSeconds;

		if (instance.m_elapsedSeconds >= instance.m_lifetimeSeconds)
		{
			instances.erase(instances.begin() + i);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForInstances(VertexBuffer& vbo, Font const& font, std::vector<FloatingTextInstance> const& instances)
{
	constexpr float outlineOffset = 0.06f; // Fraction of the text height

	static Vec2 const outlineDirections[] = { Vec2(-1.f, -1.f), Vec2(1.f, -1.f), Vec2(-1.f, 1.f), Vec2(1.f, 1.f) };
	static AABB2 visibleWorldBounds = AABB2(Vec2(StaticWorldSettings::s_visibleWorldMinsX, StaticWorldSettings::s_visibleWorldMinsY), Vec2(StaticWorldSettings::s_visibleWorldMaxsX, StaticWorldSettings::s_visibleWorldMaxsY));

	for (FloatingTextInstance const& instance : instances)
	{
		float lineWidth = font.GetLineWidth(instance.m_scale, instance.m_text);
		Vec2 renderPos = instance.m_pos;
		Vec2 renderDims = Vec2(lineWidth, instance.m_scale);
		AABB2 textBounds = AABB2(renderPos - (renderDims * 0.5f), renderPos + (renderDims * 0.5f));
		textBounds.ClampInside(visibleWorldBounds);

		Rgba8 tint = instance.m_tint;
		if (instance.m_fadeOutSeconds > 0.f)
		{
			float secondsLeft = instance.m_lifetimeSeconds - instance.m_elapsedSeconds;
			tint.a = static_cast<unsigned char>(static_cast<float>(tint.a) * MathUtils::Clamp01F(secondsLeft / instance.m_fadeOutSeconds));
		}

		if (instance.m_hasOutline)
		{
			Rgba8 outlineTint = Rgba8(0, 0, 0, tint.a);
			float offset = outlineOffset * instance.m_scale;
			for (Vec2 const& direction : outlineDirections)
			{
				font.AddVertsForAlignedText2D(vbo, textBounds.GetCenter() + direction * offset, Vec2::ZeroVector, instance.m_scale, instance.m_text, outlineTint);
			}
		}
		font.AddVertsForAlignedText2D(vbo, textBounds.GetCenter(), Vec2::ZeroVector, instance.m_scale, instance.m_text, tint);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SFloatingText::Run(SystemContext const& context) const
{
    // Read Dependencies

	// Write Dependencies
	SCFloatingText& floatingText = context.GetSingleton<SCFloatingText>();
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	// Update

	float realTimeDeltaSeconds = context.GetRealTimeDeltaSeconds();
	UpdateInstances(floatingText.m_combatTextInstances, realTimeDeltaSeconds);
	UpdateInstances(floatingText.m_floatingTextInstances, realTimeDeltaSeconds);

	// Render 

	Font const* defaultFont = renderer.GetDefaultFont();
	if (!defaultFont)
	{
		return;
	}

	VertexBuffer& immediateVbo = *renderer.GetVertexBuffer(scRenderer.m_immediateVBO);
	immediateVbo.ClearVerts();

	AddVertsForInstances(immediateVbo, *defaultFont, floatingText.m_combatTextInstances);
	AddVertsForInstances(immediateVbo, *defaultFont, floatingText.m_floatingTextInstances);

	defaultFont->SetRendererState(renderer);
	renderer.DrawVertexBuffer(immediateVbo);
}
