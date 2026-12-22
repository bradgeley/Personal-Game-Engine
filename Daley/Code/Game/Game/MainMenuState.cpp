// Bradley Christensen - 2022-2026
#include "MainMenuState.h"
#include "GameVersion.h"
#include "SaveGame.h"
#include "SCRunData.h"
#include "SettingsMenu.h"
#include "UserSettings.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/UI/UILayout.h"
#include "Engine/Window/Window.h"



// In UI units, see UIContext
constexpr float MENU_MARGIN = 60.f;
constexpr float MENU_BUTTON_HEIGHT = 60.f;
constexpr float MENU_BUTTON_GAP = 18.f;

// A web page can't close itself, so quitting there would only freeze the game
#if defined(__EMSCRIPTEN__)
constexpr bool CAN_QUIT = false;
#else
constexpr bool CAN_QUIT = true;
#endif
constexpr float MENU_BUTTON_TEXT_PADDING = 20.f; // About the same as the space above and below the text
constexpr float MENU_VERSION_MARGIN = 20.f;
constexpr float MENU_VERSION_TEXT_SIZE = 28.f;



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
static void StartRun(GameMode mode)
{
	NamedProperties props;
	props.Set<Name>("mode", mode == GameMode::Endless ? "Endless" : "Journey");
	props.Set<Name>("state", "Run");
	g_eventSystem->FireEvent("ChangeState", props);
}



//----------------------------------------------------------------------------------------------------------------------
// Adds one button to the top of what's left of the column. A hotkey of 0 means none, and a null image means a plain button
//
static bool MainMenuButton(UIContext& ui, AABB2& column, GridSpriteSheet const* image, char const* text, int hotkey = 0)
{
	UIButtonParams params;
	params.m_hotkey = hotkey;
	params.m_image = image;
	params.m_textAlignment = Font::AlignLeftCenter;
	params.m_textPadding = MENU_BUTTON_TEXT_PADDING;
	return ui.Button(text, UILayout::CutTop(column, MENU_BUTTON_HEIGHT, MENU_BUTTON_GAP), text, params);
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
	DevConsoleUtils::AddDevConsoleCommand("StartSeededMap", &MainMenuState::StartSeededMap, "biome", DevConsoleArgType::Name, "map", DevConsoleArgType::Name, "seed", DevConsoleArgType::UInt);
	DevConsoleUtils::AddDevConsoleCommand("load", &SaveGame::LoadCommand, "filepath", DevConsoleArgType::String);

	m_versionText = "v" + GameVersion::GetVersionString();
	m_isSaveOutOfDate = SaveGame::IsSaveOutOfDate(SaveGame::s_defaultFilepath);
	m_savedGameMode = m_isSaveOutOfDate ? std::nullopt : SaveGame::GetSavedGameMode(SaveGame::s_defaultFilepath);
	m_backgroundSheet = g_assetManager->LoadSynchronous<GridSpriteSheet>("Data/SpriteSheets/MainMenuBackground.xml");
	m_buttonSheet = g_assetManager->LoadSynchronous<GridSpriteSheet>("Data/SpriteSheets/MenuButton.xml");
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Exit(NamedProperties const& props)
{
	GameState::Exit(props);

	DevConsoleUtils::RemoveDevConsoleCommand("StartSeededEndless", &MainMenuState::StartSeededEndless);
	DevConsoleUtils::RemoveDevConsoleCommand("StartSeededRun", &MainMenuState::StartSeededRun);
	DevConsoleUtils::RemoveDevConsoleCommand("StartSeededMap", &MainMenuState::StartSeededMap);
	DevConsoleUtils::RemoveDevConsoleCommand("load", &SaveGame::LoadCommand);

	m_ui.ReleaseResources(*g_renderer);
	g_assetManager->Release(m_backgroundSheet);
	m_backgroundSheet = AssetID::Invalid;
	g_assetManager->Release(m_buttonSheet);
	m_buttonSheet = AssetID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::Update(float)
{
	m_ui.BeginFrame(*g_input, *g_window, g_renderer->GetDefaultFont());
	m_ui.Panel(m_ui.GetBounds(), Rgba8::Gray);
	AddBackground();

	if (m_isSettingsOpen)
	{
		UpdateSettings();
	}
	else if (m_newRunToConfirm.has_value())
	{
		m_ui.SetIsInteractive(false);
		UpdateMenu();
		m_ui.SetIsInteractive(true);
		UpdateConfirmNewRun();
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

	// Title in the top left, unless the background art is up, which has its own
	if (!g_assetManager->IsLoaded(m_backgroundSheet))
	{
		AABB2 const titleBounds = UILayout::Anchor(m_ui.GetBounds(), Vec2(800.f, 200.f), Font::AlignTopLeft, MENU_MARGIN);
		m_ui.Label(titleBounds, "Project Daley", Font::AlignLeftCenter, 100.f, Rgba8::AliceBlue);
	}

	// Game version in the bottom right corner, small and out of the way
	AABB2 const versionBounds = UILayout::Anchor(m_ui.GetBounds(), Vec2(400.f, 40.f), Font::AlignBottomRight, MENU_VERSION_MARGIN);
	m_ui.Label(versionBounds, m_versionText, Font::AlignRightCenter, MENU_VERSION_TEXT_SIZE, Rgba8::AliceBlue);

	GridSpriteSheet const* buttonImage = g_assetManager->Get<GridSpriteSheet>(m_buttonSheet);

	// Continue at the bottom center. 5:1 like the button image, so it isn't stretched.
	// Grayed out if the save is from an older version, so it's clear why it can't be continued
	if (m_savedGameMode.has_value() || m_isSaveOutOfDate)
	{
		UIButtonParams continueParams;
		continueParams.m_hotkey = m_isSaveOutOfDate ? 0 : static_cast<int>(KeyCode::Enter);
		continueParams.m_isEnabled = !m_isSaveOutOfDate;
		continueParams.m_image = buttonImage;
		continueParams.m_textAlignment = Font::AlignLeftCenter; // Clear of the sprinkles on the right
		continueParams.m_textPadding = MENU_BUTTON_TEXT_PADDING * 2.f;
		AABB2 const continueBounds = UILayout::Anchor(m_ui.GetBounds(), Vec2(500.f, 100.f), Font::AlignBottomCenter, MENU_MARGIN);
		char const* continueText = "Continue Run (Enter)";
		if (m_isSaveOutOfDate)
		{
			continueText = "Save is out of date";
		}
		else if (m_savedGameMode == GameMode::Endless)
		{
			continueText = "Continue Endless (Enter)";
		}
		if (m_ui.Button("Continue", continueBounds, continueText, continueParams))
		{
			choice = MainMenuChoice::Continue;
		}
	}

	// Everything else in the bottom left
	constexpr float numButtons = CAN_QUIT ? 4.f : 3.f;
	constexpr float columnHeight = numButtons * MENU_BUTTON_HEIGHT + (numButtons - 1.f) * MENU_BUTTON_GAP;
	AABB2 column = UILayout::Anchor(m_ui.GetBounds(), Vec2(300.f, columnHeight), Font::AlignBottomLeft, MENU_MARGIN);
	// Enter continues if it can. With an out of date save it does nothing, so it doesn't start a run over it by surprise.
	bool const hasSave = m_savedGameMode.has_value() || m_isSaveOutOfDate;
	int const defaultHotkey = hasSave ? 0 : static_cast<int>(KeyCode::Enter);
	if (MainMenuButton(m_ui, column, buttonImage, "New Run", defaultHotkey))
	{
		choice = MainMenuChoice::StartJourney;
	}
	if (MainMenuButton(m_ui, column, buttonImage, "New Endless"))
	{
		choice = MainMenuChoice::StartEndless;
	}
	if (MainMenuButton(m_ui, column, buttonImage, "Settings (S)", 'S'))
	{
		choice = MainMenuChoice::OpenSettings;
	}
	if constexpr (CAN_QUIT)
	{
		if (MainMenuButton(m_ui, column, buttonImage, "Quit (Esc)", static_cast<int>(KeyCode::Escape)))
		{
			choice = MainMenuChoice::Quit;
		}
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
			StartOrConfirmNewRun(GameMode::Journey);
			break;
		}
		case MainMenuChoice::StartEndless:
		{
			StartOrConfirmNewRun(GameMode::Endless);
			break;
		}
		case MainMenuChoice::OpenSettings:
		{
			m_isSettingsOpen = true;
			m_settingsMenu = SettingsMenuState();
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
// Covers the whole screen without stretching. Cuts off the bottom or sides if they don't fit, to keep the logo at the top.
//
void MainMenuState::AddBackground()
{
	GridSpriteSheet const* sheet = g_assetManager->Get<GridSpriteSheet>(m_backgroundSheet);
	if (!sheet)
	{
		return;
	}

	AABB2 const screen = m_ui.GetBounds();
	float const aspect = sheet->GetSpriteAspect();
	float const width = MathUtils::Max(screen.GetWidth(), screen.GetHeight() * aspect);
	m_ui.Image(UILayout::Anchor(screen, Vec2(width, width / aspect), Font::AlignTopCenter), *sheet, 0, Rgba8::White);

	AABB2 disclaimerBounds = UILayout::Anchor(screen, Vec2(560.f, 100.f), Font::AlignTopRight, 20.f);
	m_ui.BackgroundPanel(disclaimerBounds);
	m_ui.FittedLabel(UILayout::CutTop(disclaimerBounds, 50.f), "Temp splash art by ChatGPT");
	m_ui.FittedLabel(disclaimerBounds, "All other art by Bradley Christensen");
}



//----------------------------------------------------------------------------------------------------------------------
// There's only one save, so playing a new run overwrites it
//
void MainMenuState::StartOrConfirmNewRun(GameMode mode)
{
	if (m_savedGameMode.has_value())
	{
		m_newRunToConfirm = mode;
	}
	else
	{
		StartRun(mode);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Enter does nothing here, because on the menu behind it, it means continuing the saved run
//
void MainMenuState::UpdateConfirmNewRun()
{
	constexpr float buttonGap = 20.f;

	m_ui.Panel(m_ui.GetBounds(), Rgba8(0, 0, 0, 120));

	AABB2 column = UILayout::Anchor(m_ui.GetBounds(), Vec2(800.f, 330.f), Font::AlignCentered);
	m_ui.Panel(column);
	column.Squeeze(40.f);

	bool const isNewRunEndless = m_newRunToConfirm == GameMode::Endless;
	bool const isSavedRunEndless = m_savedGameMode == GameMode::Endless;
	m_ui.Label(UILayout::CutTop(column, 70.f, 10.f), isNewRunEndless ? "Start a New Endless?" : "Start a New Run?", Font::AlignCentered, 60.f, Rgba8::AliceBlue);
	m_ui.FittedLabel(UILayout::CutTop(column, 60.f, 40.f), isSavedRunEndless ? "Your saved endless will be overwritten." : "Your saved run will be overwritten.");

	UIButtonParams overwriteParams;
	overwriteParams.m_hotkey = 'Y';
	UIButtonParams cancelParams;
	cancelParams.m_hotkey = static_cast<int>(KeyCode::Escape);

	AABB2 const overwriteBounds = UILayout::CutLeft(column, (column.GetWidth() - buttonGap) * 0.5f, buttonGap);
	bool const didOverwrite = m_ui.Button("OverwriteSave", overwriteBounds, "Overwrite (Y)", overwriteParams);
	bool const didCancel = m_ui.Button("CancelNewRun", column, "Cancel (Esc)", cancelParams);
	if (didCancel)
	{
		m_newRunToConfirm.reset();
	}
	else if (didOverwrite)
	{
		StartRun(m_newRunToConfirm.value());
		m_newRunToConfirm.reset();
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MainMenuState::UpdateSettings()
{
	SettingsMenuResult const result = SettingsMenu::Update(m_ui, m_settingsMenu, g_userSettings);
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



//----------------------------------------------------------------------------------------------------------------------
// An endless run from the seed, on the given biome and map instead of the endless one. RunState checks the names, since
// the defs aren't loaded on the main menu.
//
bool MainMenuState::StartSeededMap(NamedProperties& args)
{
	if (!args.Contains("biome") || !args.Contains("map") || !args.Contains("seed"))
	{
		DevConsoleUtils::LogError("Start with a biome, map and seed, e.g. StartSeededMap river double 12345");
		return false;
	}

	NamedProperties props;
	props.Set<Name>("mode", "Endless");
	props.Set<Name>("state", "Run");
	props.Set<uint32_t>("seed", args.Get<uint32_t>("seed", 0));
	props.Set<Name>("biome", args.Get<Name>("biome", Name::Invalid));
	props.Set<Name>("map", args.Get<Name>("map", Name::Invalid));
	g_eventSystem->FireEvent("ChangeState", props);
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Starting Endless run with seed %u on %s %s", props.Get<uint32_t>("seed", 0), props.Get<Name>("biome", Name::Invalid).ToCStr(), props.Get<Name>("map", Name::Invalid).ToCStr());
	return false;
}
