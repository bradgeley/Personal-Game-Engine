// Bradley Christensen - 2022-2026
#include "UserSettings.h"
#include "Engine/Core/FileUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include <string>



//----------------------------------------------------------------------------------------------------------------------
// THE user settings
//
UserSettings g_userSettings;



//----------------------------------------------------------------------------------------------------------------------
static constexpr char const* USER_SETTINGS_FILEPATH = "Save/settings.xml";
static constexpr float SECONDS_UNCHANGED_BEFORE_WRITING = 1.f; // So dragging the edge of the window doesn't write every frame
static constexpr int MIN_WINDOWED_RESOLUTION = 200;
static constexpr int MAX_WINDOWED_RESOLUTION = 8192;



//----------------------------------------------------------------------------------------------------------------------
static UserSettings s_settingsInFile; // Or what we last tried to write, so a failed write isn't tried again every frame
static UserSettings s_settingsLastFrame;
static float s_secondsUnchanged = 0.f;



//----------------------------------------------------------------------------------------------------------------------
static char const* GetOnOffString(bool isOn)
{
	return isOn ? "on" : "off";
}



//----------------------------------------------------------------------------------------------------------------------
// Anything missing, or that isn't the right type, is left as it was
//
static void ReadSettingsFile(UserSettings& settings)
{
	std::string fileContents;
	if (FileUtils::FileReadToString(USER_SETTINGS_FILEPATH, fileContents) <= 0)
	{
		return; // Nothing has been changed yet
	}

	XmlDocument document;
	XmlError error = document.Parse(fileContents.c_str(), fileContents.size());
	XmlElement const* root = document.RootElement();
	if (error != XmlError::XML_SUCCESS || root == nullptr)
	{
		DevConsoleUtils::LogWarning("Could not read %s, using the default settings: %s", USER_SETTINGS_FILEPATH, document.ErrorStr());
		return;
	}

	if (XmlElement const* video = root->FirstChildElement("Video"))
	{
		video->QueryBoolAttribute("msaa", &settings.m_isMSAAOn);
		video->QueryBoolAttribute("vsync", &settings.m_isVSyncOn);
		video->QueryIntAttribute("maxFPS", &settings.m_maxFPS);
		settings.m_windowMode = GetWindowModeFromName(XmlUtils::ParseXmlAttribute(*video, "windowMode", ""), settings.m_windowMode);
		settings.m_windowedResolution = XmlUtils::ParseXmlAttribute(*video, "windowedResolution", settings.m_windowedResolution);
	}

	if (XmlElement const* game = root->FirstChildElement("Game"))
	{
		game->QueryBoolAttribute("autoSave", &settings.m_isAutoSaveOn);
	}

	// The file can be edited by hand
	settings.m_maxFPS = MathUtils::Max(settings.m_maxFPS, 0);
	settings.m_windowedResolution.x = MathUtils::Clamp(settings.m_windowedResolution.x, MIN_WINDOWED_RESOLUTION, MAX_WINDOWED_RESOLUTION);
	settings.m_windowedResolution.y = MathUtils::Clamp(settings.m_windowedResolution.y, MIN_WINDOWED_RESOLUTION, MAX_WINDOWED_RESOLUTION);
}



//----------------------------------------------------------------------------------------------------------------------
static void WriteSettingsFile(UserSettings const& settings)
{
	s_settingsInFile = settings;

	XmlDocument document;
	XmlElement* root = document.NewElement("UserSettings");
	document.InsertEndChild(root);

	XmlElement* video = document.NewElement("Video");
	root->InsertEndChild(video);
	video->SetAttribute("msaa", settings.m_isMSAAOn);
	video->SetAttribute("vsync", settings.m_isVSyncOn);
	video->SetAttribute("maxFPS", settings.m_maxFPS);
	video->SetAttribute("windowMode", GetWindowModeName(settings.m_windowMode));
	video->SetAttribute("windowedResolution", StringUtils::StringF("%d,%d", settings.m_windowedResolution.x, settings.m_windowedResolution.y).c_str());

	XmlElement* game = document.NewElement("Game");
	root->InsertEndChild(game);
	game->SetAttribute("autoSave", settings.m_isAutoSaveOn);

	tinyxml2::XMLPrinter printer;
	document.Print(&printer);

	size_t numBytes = static_cast<size_t>(printer.CStrSize()) - 1; // Without the null terminator
	if (!FileUtils::FileReplace(USER_SETTINGS_FILEPATH, reinterpret_cast<uint8_t const*>(printer.CStr()), numBytes))
	{
		DevConsoleUtils::LogError("Could not save the user settings to %s", USER_SETTINGS_FILEPATH);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The renderer and window have their own console commands, and the window can be resized, so they know the latest
//
static void CopyFromRendererAndWindow(UserSettings& settings)
{
	RendererUserSettings rendererSettings = g_renderer->GetPerUserSettings();
	settings.m_isMSAAOn = rendererSettings.m_msaaEnabled;
	settings.m_isVSyncOn = rendererSettings.m_vsyncEnabled;
	settings.m_maxFPS = rendererSettings.m_maxFPS;

	settings.m_windowMode = g_window->m_userSettings.m_windowMode;
	settings.m_windowedResolution = g_window->m_userSettings.m_windowedResolution;
}



//----------------------------------------------------------------------------------------------------------------------
static bool ToggleAutoSaveCommand(NamedProperties&)
{
	g_userSettings.m_isAutoSaveOn = !g_userSettings.m_isAutoSaveOn;
	DevConsoleUtils::LogSuccess("Auto save is %s", GetOnOffString(g_userSettings.m_isAutoSaveOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool PrintUserSettingsCommand(NamedProperties&)
{
	UserSettings const& settings = g_userSettings;
	DevConsoleUtils::Log(Rgba8::AliceBlue, "MSAA: %s (ToggleMSAA)", GetOnOffString(settings.m_isMSAAOn));
	DevConsoleUtils::Log(Rgba8::AliceBlue, "VSync: %s (ToggleVSync)", GetOnOffString(settings.m_isVSyncOn));
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Max FPS: %d, 0 means no cap (SetMaxFPS)", settings.m_maxFPS);
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Window mode: %s, %d x %d when windowed (SetWindowMode)", GetWindowModeName(settings.m_windowMode), settings.m_windowedResolution.x, settings.m_windowedResolution.y);
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Auto save: %s (ToggleAutoSave)", GetOnOffString(settings.m_isAutoSaveOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
void UserSettings::Startup()
{
	DevConsoleUtils::AddDevConsoleCommand("UserSettings", &PrintUserSettingsCommand);
	DevConsoleUtils::AddDevConsoleCommand("ToggleAutoSave", &ToggleAutoSaveCommand);

	ReadSettingsFile(*this);
	Apply();

	s_settingsInFile = *this;
	s_settingsLastFrame = *this;
}



//----------------------------------------------------------------------------------------------------------------------
void UserSettings::Update(float deltaSeconds)
{
	CopyFromRendererAndWindow(*this);

	s_secondsUnchanged = IsSameAs(s_settingsLastFrame) ? s_secondsUnchanged + deltaSeconds : 0.f;
	s_settingsLastFrame = *this;

	if (s_secondsUnchanged >= SECONDS_UNCHANGED_BEFORE_WRITING && !IsSameAs(s_settingsInFile))
	{
		WriteSettingsFile(*this);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void UserSettings::Shutdown()
{
	CopyFromRendererAndWindow(*this);
	if (!IsSameAs(s_settingsInFile))
	{
		WriteSettingsFile(*this);
	}

	DevConsoleUtils::RemoveDevConsoleCommand("UserSettings", &PrintUserSettingsCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleAutoSave", &ToggleAutoSaveCommand);
}



//----------------------------------------------------------------------------------------------------------------------
void UserSettings::Apply()
{
	// These do nothing if it's already set to that
	g_renderer->SetMSAA(m_isMSAAOn);
	g_renderer->SetVSync(m_isVSyncOn);
	g_renderer->SetMaxFPS(m_maxFPS);
	g_window->SetWindowedResolution(m_windowedResolution); // First, so switching to windowed uses it
	g_window->SetWindowMode(m_windowMode);

	g_eventSystem->FireEvent("UserSettingsChanged");
}



//----------------------------------------------------------------------------------------------------------------------
bool UserSettings::IsSameAs(UserSettings const& other) const
{
	return m_isMSAAOn == other.m_isMSAAOn
		&& m_isVSyncOn == other.m_isVSyncOn
		&& m_maxFPS == other.m_maxFPS
		&& m_windowMode == other.m_windowMode
		&& m_windowedResolution == other.m_windowedResolution
		&& m_isAutoSaveOn == other.m_isAutoSaveOn;
}
