// Bradley Christensen - 2022-2026
#include "MainMenuState.h"
#include "SaveGame.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include "Engine/Window/Window.h"



static constexpr char const* MAIN_MENU_FONT_NAME = "Data/Fonts/Gypsy.fnt";



//----------------------------------------------------------------------------------------------------------------------
// Starts a run in the given mode ("Endless" or "Journey") with the seed from the console args. RunState uses the seed
// instead of a random one, so the run's maps come out the same every time.
static bool StartRunWithSeed(Name mode, NamedProperties& args)
{
	if (!args.Contains("seed"))
	{
		DevConsoleUtils::LogError("Start a seeded run with a seed, e.g. StartSeeded%s 12345", mode == "Endless" ? "Endless" : "Run");
		return false;
	}

	NamedProperties props;
	props.Set<Name>("mode", mode);
	props.Set<Name>("state", "Run");
	props.Set<uint32_t>("seed", args.Get<uint32_t>("seed", 0));
	g_eventSystem->FireEvent("ChangeState", props);
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Starting %s run with seed %u", mode.ToCStr(), props.Get<uint32_t>("seed", 0));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
MainMenuState::MainMenuState()
{
	m_name = "MainMenu";
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Enter(NamedProperties const& props)
{
	GameState::Enter(props);

	DevConsoleUtils::AddDevConsoleCommand("StartSeededEndless", &MainMenuState::StartSeededEndless, "seed", DevConsoleArgType::UInt);
	DevConsoleUtils::AddDevConsoleCommand("StartSeededRun", &MainMenuState::StartSeededRun, "seed", DevConsoleArgType::UInt);
	DevConsoleUtils::AddDevConsoleCommand("load", &SaveGame::LoadCommand, "filepath", DevConsoleArgType::String);
	DevConsoleUtils::AddDevConsoleCommand("ToggleAutoSave", &SaveGame::ToggleAutoSaveCommand);

	m_untexturedVerts = g_renderer->MakeVertexBuffer<Vertex_PCU>();
	m_textVerts = g_renderer->MakeVertexBuffer<Vertex_PCU>();

	IntVec2 windowDims = g_window->GetActualWindowResolution();
	m_camera.SetOrthoDims2D(Vec2(windowDims));
	AABB2 cameraBounds = m_camera.GetOrthoBounds2D();

	VertexBuffer& textVBO = *g_renderer->GetVertexBuffer(m_textVerts);
	VertexBuffer& untexturedVBO = *g_renderer->GetVertexBuffer(m_untexturedVerts);

	VertexUtils::AddVertsForAABB2(untexturedVBO, cameraBounds, Rgba8::Gray);

	m_fontID = g_assetManager->LoadSynchronous<Font>(MAIN_MENU_FONT_NAME);
	Font const* font = g_assetManager->Get<Font>(m_fontID);
	ASSERT_OR_DIE(font != nullptr, StringUtils::StringF("Failed to load %s for MainMenu!", MAIN_MENU_FONT_NAME));

	if (font)
	{
		constexpr float bottomTextPadding = 50.f;
		std::string instructionText = "Press Space to Start Journey\nPress Enter to Start Endless Mode\nPress ESC to quit";
		if (SaveGame::DoesSaveExist(SaveGame::s_defaultFilepath))
		{
			instructionText = "Press C to Continue\n" + instructionText;
		}
		font->AddVertsForAlignedText2D(textVBO, cameraBounds.GetCenter(), Vec2::ZeroVector, 100.f, "Main Menu", Rgba8::AliceBlue);
		font->AddVertsForAlignedText2D(textVBO, cameraBounds.GetBottomCenter() + Vec2(0.f, bottomTextPadding), Vec2(0.f, 1.f), 50.f, instructionText, Rgba8::Yellow);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Exit(NamedProperties const& props)
{
	GameState::Exit(props);

	DevConsoleUtils::RemoveDevConsoleCommand("StartSeededEndless", &MainMenuState::StartSeededEndless);
	DevConsoleUtils::RemoveDevConsoleCommand("StartSeededRun", &MainMenuState::StartSeededRun);
	DevConsoleUtils::RemoveDevConsoleCommand("load", &SaveGame::LoadCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleAutoSave", &SaveGame::ToggleAutoSaveCommand);

	g_renderer->ReleaseVertexBuffer(m_untexturedVerts);
	g_renderer->ReleaseVertexBuffer(m_textVerts);
	g_assetManager->Release(m_fontID);
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Update(float)
{
	if (g_input->WasKeyJustPressed(KeyCode::Escape))
	{
		g_eventSystem->FireEvent("Quit");
	}
	else if (g_input->WasKeyJustPressed('C') && SaveGame::DoesSaveExist(SaveGame::s_defaultFilepath))
	{
		SaveGame::RequestLoad(SaveGame::s_defaultFilepath);
	}
	else if (g_input->WasKeyJustPressed(KeyCode::Space))
	{
		NamedProperties props;
		props.Set<Name>("mode", "Journey");
		props.Set<Name>("state", "Run");
		g_eventSystem->FireEvent("ChangeState", props);
	}
	else if (g_input->WasKeyJustPressed(KeyCode::Enter))
	{
		NamedProperties props;
		props.Set<Name>("mode", "Endless");
		props.Set<Name>("state", "Run");
		g_eventSystem->FireEvent("ChangeState", props);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Render() const
{
	g_renderer->BeginCameraAndWindow(&m_camera, g_window);

	g_renderer->BindTexture();
	g_renderer->BindShader();
	g_renderer->DrawVertexBuffer(m_untexturedVerts);

	Font const* font = g_assetManager->Get<Font>(m_fontID);
	font->SetRendererState(*g_renderer);
	g_renderer->DrawVertexBuffer(m_textVerts);
}



//----------------------------------------------------------------------------------------------------------------------
bool MainMenuState::StartSeededEndless(NamedProperties& args)
{
	return StartRunWithSeed("Endless", args);
}



//----------------------------------------------------------------------------------------------------------------------
bool MainMenuState::StartSeededRun(NamedProperties& args)
{
	return StartRunWithSeed("Journey", args);
}