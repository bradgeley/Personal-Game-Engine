// Bradley Christensen - 2022-2026
#include "SFloatingText.h"
#include "GameCommon.h"
#include "SCCamera.h"
#include "SCFloatingText.h"
#include "SCRenderer.h"
#include "WorldSettings.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/EngineConstantBuffers.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
void SFloatingText::Startup()
{
	m_runOnMainThread = true; // Draws
	AddWriteDependencies<SCFloatingText, SCRenderer>();

	DevConsoleUtils::AddDevConsoleCommand("FloatingText", SFloatingText::SpawnFloatingText, "text", DevConsoleArgType::String);
}



//----------------------------------------------------------------------------------------------------------------------
void SFloatingText::Shutdown() const
{
	DevConsoleUtils::RemoveDevConsoleCommand("FloatingText", SFloatingText::SpawnFloatingText);
}



//----------------------------------------------------------------------------------------------------------------------
bool SFloatingText::SpawnFloatingText(NamedProperties& args)
{
	SCCamera const& camera = g_ecs->GetSingleton<SCCamera>();
	SCFloatingText& floatingText = g_ecs->GetSingleton<SCFloatingText>();

	AABB2 cameraBounds = camera.m_worldCamera.GetTranslatedOrthoBounds2D(); // Panning moves the camera, not its ortho bounds
	float cameraHeight = cameraBounds.GetHeight();

	FloatingTextInstance& instance = floatingText.m_floatingTextInstances.emplace_back();
	instance.m_text = args.Get<std::string>("text", std::string("Fires$Raspberry$AKZr"));
	instance.m_pos = cameraBounds.GetCenter();
	instance.m_velocity = Vec2(0.f, 0.01f * cameraHeight);
	instance.m_scale = 0.08f * cameraHeight;
	instance.m_lifetimeSeconds = 6.f;
	instance.m_fadeOutSeconds = 1.f;
	instance.m_hasOutline = true;
	instance.m_tint = Rgba8::Crimson;
	return false;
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
// The font's soft edge only reaches a few pixels past the glyph, so the outline can't be much thicker than this
//
static FontConstants GetOutlineFontConstants()
{
	// Fill edge at alpha 0.46 like other text, outline edge at 0.05
	constexpr float boldness = 0.54f;
	constexpr float antiAlias = 0.5f;
	constexpr float outlineThickness = 0.41f;
	return FontConstants(Rgba8::Black, boldness, antiAlias, outlineThickness);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForInstances(VertexBuffer& vbo, Font const& font, std::vector<FloatingTextInstance> const& instances, bool hasOutline)
{
	static AABB2 visibleWorldBounds = AABB2(Vec2(StaticWorldSettings::s_visibleWorldMinsX, StaticWorldSettings::s_visibleWorldMinsY), Vec2(StaticWorldSettings::s_visibleWorldMaxsX, StaticWorldSettings::s_visibleWorldMaxsY));

	for (FloatingTextInstance const& instance : instances)
	{
		if (instance.m_hasOutline != hasOutline)
		{
			continue;
		}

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

	defaultFont->SetRendererState(renderer);
	VertexBuffer& immediateVbo = *renderer.GetVertexBuffer(scRenderer.m_immediateVBO);

	// Outlined text, the font shader draws the outline from the glyph's soft edge
	immediateVbo.ClearVerts();
	AddVertsForInstances(immediateVbo, *defaultFont, floatingText.m_combatTextInstances, true);
	AddVertsForInstances(immediateVbo, *defaultFont, floatingText.m_floatingTextInstances, true);
	renderer.SetFontConstants(GetOutlineFontConstants());
	renderer.DrawVertexBuffer(immediateVbo);
	renderer.ResetFontConstants();

	// Plain text
	immediateVbo.ClearVerts();
	AddVertsForInstances(immediateVbo, *defaultFont, floatingText.m_combatTextInstances, false);
	AddVertsForInstances(immediateVbo, *defaultFont, floatingText.m_floatingTextInstances, false);
	renderer.DrawVertexBuffer(immediateVbo);
}
