// Bradley Christensen - 2022-2026
#include "UserSettings.h"
#include "Engine/Audio/AudioSystem.h"
#include "Engine/Core/FileUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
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
static RendererBackend s_requestedRendererBackend = RendererBackend::Default; // From ReadRendererBackendEarly, to warn if it wasn't used



//----------------------------------------------------------------------------------------------------------------------
static char const* GetOnOffString(bool isOn)
{
	return isOn ? "on" : "off";
}



//----------------------------------------------------------------------------------------------------------------------
static float GetValidVolume(float volume)
{
	return std::isfinite(volume) ? MathUtils::Clamp01F(volume) : 0.f;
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
		settings.m_rendererBackend = RendererUtils::GetBackendFromName(video->Attribute("renderer"), settings.m_rendererBackend);
	}

	if (XmlElement const* audio = root->FirstChildElement("Audio"))
	{
		audio->QueryBoolAttribute("musicOn", &settings.m_isMusicOn);
		audio->QueryFloatAttribute("musicVolume", &settings.m_musicVolume);
		audio->QueryFloatAttribute("sfxVolume", &settings.m_sfxVolume);
	}

	if (XmlElement const* game = root->FirstChildElement("Game"))
	{
		game->QueryBoolAttribute("autoSave", &settings.m_isAutoSaveOn);
		game->QueryBoolAttribute("combatText", &settings.m_isCombatTextOn);
		game->QueryBoolAttribute("autoOpenModifiers", &settings.m_isAutoOpenModifiersOn);
	}

	if (XmlElement const* controls = root->FirstChildElement("Controls"))
	{
		settings.m_keyBindings.ReadFromXml(*controls);
	}

	// The file can be edited by hand
	settings.m_maxFPS = MathUtils::Max(settings.m_maxFPS, 0);
	settings.m_windowedResolution.x = MathUtils::Clamp(settings.m_windowedResolution.x, MIN_WINDOWED_RESOLUTION, MAX_WINDOWED_RESOLUTION);
	settings.m_windowedResolution.y = MathUtils::Clamp(settings.m_windowedResolution.y, MIN_WINDOWED_RESOLUTION, MAX_WINDOWED_RESOLUTION);
	settings.m_musicVolume = GetValidVolume(settings.m_musicVolume);
	settings.m_sfxVolume = GetValidVolume(settings.m_sfxVolume);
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
	video->SetAttribute("renderer", RendererUtils::GetBackendName(settings.m_rendererBackend));

	XmlElement* audio = document.NewElement("Audio");
	root->InsertEndChild(audio);
	audio->SetAttribute("musicOn", settings.m_isMusicOn);
	audio->SetAttribute("musicVolume", StringUtils::StringF("%g", settings.m_musicVolume).c_str());
	audio->SetAttribute("sfxVolume", StringUtils::StringF("%g", settings.m_sfxVolume).c_str());

	XmlElement* game = document.NewElement("Game");
	root->InsertEndChild(game);
	game->SetAttribute("autoSave", settings.m_isAutoSaveOn);
	game->SetAttribute("combatText", settings.m_isCombatTextOn);
	game->SetAttribute("autoOpenModifiers", settings.m_isAutoOpenModifiersOn);

	XmlElement* controls = document.NewElement("Controls");
	root->InsertEndChild(controls);
	settings.m_keyBindings.WriteToXml(*controls);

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
static bool ToggleMusicCommand(NamedProperties&)
{
	g_userSettings.m_isMusicOn = !g_userSettings.m_isMusicOn;
	g_eventSystem->FireEvent("UserSettingsChanged"); // Not Apply, that would undo a video setting changed earlier this frame
	DevConsoleUtils::LogSuccess("Music is %s", GetOnOffString(g_userSettings.m_isMusicOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool SetMusicVolumeCommand(NamedProperties& args)
{
	g_userSettings.m_musicVolume = GetValidVolume(args.Get("volume", g_userSettings.m_musicVolume));
	g_eventSystem->FireEvent("UserSettingsChanged");
	DevConsoleUtils::LogSuccess("Music volume is %.2f, music is %s", g_userSettings.m_musicVolume, GetOnOffString(g_userSettings.m_isMusicOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool SetSfxVolumeCommand(NamedProperties& args)
{
	g_userSettings.m_sfxVolume = GetValidVolume(args.Get("volume", g_userSettings.m_sfxVolume));
	g_eventSystem->FireEvent("UserSettingsChanged");
	DevConsoleUtils::LogSuccess("SFX volume is %.2f", g_userSettings.m_sfxVolume);
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
// Each channel's volume applies to every sound on it, so music keeps its volume when a new song starts
//
static bool ApplyChannelVolumes(NamedProperties&)
{
	if (g_audioSystem)
	{
		g_audioSystem->SetChannelVolume(AudioChannel::Music, g_userSettings.m_musicVolume);
		g_audioSystem->SetChannelVolume(AudioChannel::Sfx, g_userSettings.m_sfxVolume);
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool ToggleAutoSaveCommand(NamedProperties&)
{
	g_userSettings.m_isAutoSaveOn = !g_userSettings.m_isAutoSaveOn;
	DevConsoleUtils::LogSuccess("Auto save is %s", GetOnOffString(g_userSettings.m_isAutoSaveOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool ToggleCombatTextCommand(NamedProperties&)
{
	g_userSettings.m_isCombatTextOn = !g_userSettings.m_isCombatTextOn;
	DevConsoleUtils::LogSuccess("Combat text is %s", GetOnOffString(g_userSettings.m_isCombatTextOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool ToggleAutoOpenModifiersCommand(NamedProperties&)
{
	g_userSettings.m_isAutoOpenModifiersOn = !g_userSettings.m_isAutoOpenModifiersOn;
	DevConsoleUtils::LogSuccess("Opening modifiers on level up is %s", GetOnOffString(g_userSettings.m_isAutoOpenModifiersOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool ToggleMSAACommand(NamedProperties&)
{
	g_userSettings.m_isMSAAOn = !g_userSettings.m_isMSAAOn;
	g_renderer->SetMSAA(g_userSettings.m_isMSAAOn);
	DevConsoleUtils::LogSuccess("MSAA is %s", GetOnOffString(g_userSettings.m_isMSAAOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool ToggleVSyncCommand(NamedProperties&)
{
	g_userSettings.m_isVSyncOn = !g_userSettings.m_isVSyncOn;
	g_renderer->SetVSync(g_userSettings.m_isVSyncOn);
	DevConsoleUtils::LogSuccess("VSync is %s", GetOnOffString(g_userSettings.m_isVSyncOn));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool SetRendererCommand(NamedProperties& args)
{
	std::string name = args.Get<std::string>("name", "");
	RendererBackend backend = RendererUtils::GetBackendFromName(name.c_str(), RendererBackend::Default);
	if (backend == RendererBackend::Default || !RendererUtils::IsBackendCompiledIn(backend))
	{
		DevConsoleUtils::LogError("Unknown or unavailable renderer: %s", name.c_str());
		return false;
	}

	g_userSettings.m_rendererBackend = backend;
	DevConsoleUtils::LogSuccess("Renderer set to %s, restart to use it", RendererUtils::GetBackendName(backend));
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
// -renderer=<name>, or the fallback if it isn't there
//
static RendererBackend GetRendererBackendFromCommandLine(RendererBackend fallback)
{
	#if defined(_WIN32)
		static constexpr char const* PREFIX = "-renderer=";
		size_t const prefixLength = strlen(PREFIX);
		for (int argIndex = 1; argIndex < __argc; ++argIndex)
		{
			char const* arg = __argv[argIndex];
			if (arg != nullptr && _strnicmp(arg, PREFIX, prefixLength) == 0)
			{
				return RendererUtils::GetBackendFromName(arg + prefixLength, fallback);
			}
		}
	#endif
	return fallback;
}



//----------------------------------------------------------------------------------------------------------------------
RendererBackend UserSettings::ReadRendererBackendEarly()
{
	UserSettings settingsInFile;
	ReadSettingsFile(settingsInFile);
	s_requestedRendererBackend = GetRendererBackendFromCommandLine(settingsInFile.m_rendererBackend);
	return s_requestedRendererBackend;
}



//----------------------------------------------------------------------------------------------------------------------
// The renderer falls back to the default when the one asked for can't run, which is easy to miss without this
//
static void WarnIfRendererFellBack()
{
	RendererBackend const runningBackend = g_renderer->GetBackend();
	if (s_requestedRendererBackend == RendererBackend::Default || s_requestedRendererBackend == runningBackend)
	{
		return;
	}

	char const* reason = RendererUtils::GetBackendUnavailableReason(s_requestedRendererBackend);
	DevConsoleUtils::LogWarning("Not using the %s renderer (%s), using %s instead", RendererUtils::GetBackendName(s_requestedRendererBackend), reason ? reason : "it failed to start", RendererUtils::GetBackendName(runningBackend));
}



//----------------------------------------------------------------------------------------------------------------------
static bool PrintUserSettingsCommand(NamedProperties&)
{
	UserSettings const& settings = g_userSettings;
	DevConsoleUtils::Log(Rgba8::AliceBlue, "MSAA: %s (ToggleMSAA)", GetOnOffString(settings.m_isMSAAOn));
	DevConsoleUtils::Log(Rgba8::AliceBlue, "VSync: %s (ToggleVSync)", GetOnOffString(settings.m_isVSyncOn));
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Max FPS: %d, 0 means no cap (SetMaxFPS)", settings.m_maxFPS);
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Window mode: %s, %d x %d when windowed (SetWindowMode)", GetWindowModeName(settings.m_windowMode), settings.m_windowedResolution.x, settings.m_windowedResolution.y);
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Renderer: %s, running %s (SetRenderer, takes effect on restart)", RendererUtils::GetBackendName(settings.m_rendererBackend), RendererUtils::GetBackendName(g_renderer->GetBackend()));
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Music: %s (ToggleBGM)", GetOnOffString(settings.m_isMusicOn));
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Music volume: %.2f (SetVolume_BGM)", settings.m_musicVolume);
	DevConsoleUtils::Log(Rgba8::AliceBlue, "SFX volume: %.2f (SetVolume_SFX)", settings.m_sfxVolume);
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Auto save: %s (ToggleAutoSave)", GetOnOffString(settings.m_isAutoSaveOn));
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Combat text: %s (ToggleCombatText)", GetOnOffString(settings.m_isCombatTextOn));
	DevConsoleUtils::Log(Rgba8::AliceBlue, "Open modifiers on level up: %s (ToggleAutoOpenModifiers)", GetOnOffString(settings.m_isAutoOpenModifiersOn));
	for (int actionIndex = 0; actionIndex < static_cast<int>(GameAction::Count); ++actionIndex)
	{
		GameAction const action = static_cast<GameAction>(actionIndex);
		std::string const keyText = settings.m_keyBindings.GetKeyText(action);
		DevConsoleUtils::Log(Rgba8::AliceBlue, "%s key: %s", KeyBindings::GetDisplayName(action), keyText.empty() ? "none" : keyText.c_str());
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
void UserSettings::Startup()
{
	DevConsoleUtils::AddDevConsoleCommand("UserSettings", &PrintUserSettingsCommand);
	DevConsoleUtils::AddDevConsoleCommand("SetRenderer", &SetRendererCommand, "name", DevConsoleArgType::String);
	DevConsoleUtils::AddDevConsoleCommand("ToggleBGM", &ToggleMusicCommand);
	DevConsoleUtils::AddDevConsoleCommand("SetVolume_BGM", &SetMusicVolumeCommand, "volume", DevConsoleArgType::Float);
	DevConsoleUtils::AddDevConsoleCommand("SetVolume_SFX", &SetSfxVolumeCommand, "volume", DevConsoleArgType::Float);
	DevConsoleUtils::AddDevConsoleCommand("ToggleAutoSave", &ToggleAutoSaveCommand);
	DevConsoleUtils::AddDevConsoleCommand("ToggleCombatText", &ToggleCombatTextCommand);
	DevConsoleUtils::AddDevConsoleCommand("ToggleAutoOpenModifiers", &ToggleAutoOpenModifiersCommand);
	DevConsoleUtils::AddDevConsoleCommand("ToggleMSAA", &ToggleMSAACommand);
	DevConsoleUtils::AddDevConsoleCommand("ToggleVSync", &ToggleVSyncCommand);

	g_eventSystem->SubscribeFunction("UserSettingsChanged", &ApplyChannelVolumes);

	ReadSettingsFile(*this);
	Apply();
	WarnIfRendererFellBack();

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
	DevConsoleUtils::RemoveDevConsoleCommand("SetRenderer", &SetRendererCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleBGM", &ToggleMusicCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("SetVolume_BGM", &SetMusicVolumeCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("SetVolume_SFX", &SetSfxVolumeCommand);

	g_eventSystem->UnsubscribeFunction("UserSettingsChanged", &ApplyChannelVolumes);
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleAutoSave", &ToggleAutoSaveCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleCombatText", &ToggleCombatTextCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleAutoOpenModifiers", &ToggleAutoOpenModifiersCommand);
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleMSAA", &ToggleMSAACommand);
	DevConsoleUtils::RemoveDevConsoleCommand("ToggleVSync", &ToggleVSyncCommand);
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
		&& m_rendererBackend == other.m_rendererBackend
		&& m_isMusicOn == other.m_isMusicOn
		&& m_musicVolume == other.m_musicVolume
		&& m_sfxVolume == other.m_sfxVolume
		&& m_isAutoSaveOn == other.m_isAutoSaveOn
		&& m_isCombatTextOn == other.m_isCombatTextOn
		&& m_isAutoOpenModifiersOn == other.m_isAutoOpenModifiersOn
		&& m_keyBindings == other.m_keyBindings;
}
