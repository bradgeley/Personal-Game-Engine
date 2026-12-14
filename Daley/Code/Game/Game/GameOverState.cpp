// Bradley Christensen - 2022-2026
#include "GameOverState.h"
#include "Engine/Assets/Font.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/UI/UILayout.h"
#include "Engine/Window/Window.h"



//----------------------------------------------------------------------------------------------------------------------
GameOverState::GameOverState()
{
	m_name = "GameOver";
}



//----------------------------------------------------------------------------------------------------------------------
void GameOverState::Exit(NamedProperties const& props)
{
	GameState::Exit(props);

	m_ui.ReleaseResources(*g_renderer);
}



//----------------------------------------------------------------------------------------------------------------------
void GameOverState::Update(float)
{
	m_ui.BeginFrame(*g_input, *g_window, g_renderer->GetDefaultFont());
	m_ui.Panel(m_ui.GetBounds(), Rgba8::DarkGreen);

	AABB2 column = UILayout::Anchor(m_ui.GetBounds(), Vec2(600.f, 340.f), Font::AlignCentered);
	m_ui.Label(UILayout::CutTop(column, 200.f, 60.f), "Congratulations!", Font::AlignCentered, 100.f, Rgba8::AliceBlue);

	UIButtonParams params;
	params.m_hotkey = static_cast<int>(KeyCode::Escape);
	if (m_ui.Button("MainMenu", column, "Main Menu (Esc)", params))
	{
		RequestStateChange("MainMenu", true);
	}

	m_ui.EndFrame();
}



//----------------------------------------------------------------------------------------------------------------------
void GameOverState::Render() const
{
	g_renderer->BeginWindow(g_window);
	m_ui.Render(*g_renderer);
}
