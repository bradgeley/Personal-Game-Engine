// Bradley Christensen - 2022-2026
#include "MainMenuState.h"
#include "SaveGame.h"
#include "SettingsMenu.h"
#include "UserSettings.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/UI/UILayout.h"
#include "Engine/Window/Window.h"



//----------------------------------------------------------------------------------------------------------------------
enum class MainMenuChoice
{
	None,
	Continue,
	StartJourney,
	StartEndless,
	OpenSettings,
	Quit,
};



//----------------------------------------------------------------------------------------------------------------------
static void StartRun(Name mode)
{
	NamedProperties props;
	props.Set<Name>("mode", mode);
	props.Set<Name>("state", "Run");
	g_eventSystem->FireEvent("ChangeState", props);
}



//----------------------------------------------------------------------------------------------------------------------
// Adds one button to the top of what's left of the column
//
static bool MainMenuButton(UIContext& ui, AABB2& column, char const* text, KeyCode hotkey)
{
	UIButtonParams params;
	params.m_hotkey = static_cast<int>(hotkey);
	return ui.Button(text, UILayout::CutTop(column, 80.f, 20.f), text, params);
}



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

	m_hasSave = SaveGame::DoesSaveExist(SaveGame::s_defaultFilepath);
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Exit(NamedProperties const& props)
{
	GameState::Exit(props);

	DevConsoleUtils::RemoveDevConsoleCommand("StartSeededEndless", &MainMenuState::StartSeededEndless);
	DevConsoleUtils::RemoveDevConsoleCommand("StartSeededRun", &MainMenuState::StartSeededRun);
	DevConsoleUtils::RemoveDevConsoleCommand("load", &SaveGame::LoadCommand);

	m_ui.ReleaseResources(*g_renderer);
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Update(float)
{
	m_ui.BeginFrame(*g_input, *g_window, g_renderer->GetDefaultFont());
	m_ui.Panel(m_ui.GetBounds(), Rgba8::Gray);

	if (m_isSettingsOpen)
	{
		UpdateSettings();
	}
	else
	{
		UpdateMenu();
	}

	m_ui.EndFrame();
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::UpdateMenu()
{
	MainMenuChoice choice = MainMenuChoice::None;

	AABB2 column = UILayout::Anchor(m_ui.GetBounds(), Vec2(600.f, 800.f), Font::AlignCentered);
	m_ui.Label(UILayout::CutTop(column, 200.f, 60.f), "Project Daley", Font::AlignCentered, 100.f, Rgba8::AliceBlue);

	if (m_hasSave && MainMenuButton(m_ui, column, "Continue (C)", static_cast<KeyCode>('C')))
	{
		choice = MainMenuChoice::Continue;
	}
	if (MainMenuButton(m_ui, column, "Start Journey (Space)", KeyCode::Space))
	{
		choice = MainMenuChoice::StartJourney;
	}
	if (MainMenuButton(m_ui, column, "Start Endless (Enter)", KeyCode::Enter))
	{
		choice = MainMenuChoice::StartEndless;
	}
	if (MainMenuButton(m_ui, column, "Settings (S)", static_cast<KeyCode>('S')))
	{
		choice = MainMenuChoice::OpenSettings;
	}
	if (MainMenuButton(m_ui, column, "Quit (Esc)", KeyCode::Escape))
	{
		choice = MainMenuChoice::Quit;
	}

	// After the whole menu, so only one thing happens even if several buttons were clicked in one slow frame
	switch (choice)
	{
		case MainMenuChoice::Continue:
		{
			SaveGame::RequestLoad(SaveGame::s_defaultFilepath);
			break;
		}
		case MainMenuChoice::StartJourney:
		{
			StartRun("Journey");
			break;
		}
		case MainMenuChoice::StartEndless:
		{
			StartRun("Endless");
			break;
		}
		case MainMenuChoice::OpenSettings:
		{
			m_isSettingsOpen = true;
			break;
		}
		case MainMenuChoice::Quit:
		{
			g_eventSystem->FireEvent("Quit");
			break;
		}
		default:
		{
			break;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::UpdateSettings()
{
	SettingsMenuResult const result = SettingsMenu::Update(m_ui, g_userSettings);
	if (result.m_didChange)
	{
		g_userSettings.Apply();
	}
	if (result.m_didClose)
	{
		m_isSettingsOpen = false;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Render() const
{
	g_renderer->BeginWindow(g_window);
	m_ui.Render(*g_renderer);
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
