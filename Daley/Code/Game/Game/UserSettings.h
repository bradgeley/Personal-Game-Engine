// Bradley Christensen - 2022-2026
#pragma once
#include "KeyBindings.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Renderer/RendererUtils.h"
#include "Engine/Window/Window.h"



//----------------------------------------------------------------------------------------------------------------------
// THE user settings
//
extern struct UserSettings g_userSettings;



//----------------------------------------------------------------------------------------------------------------------
// UserSettings
//
// The player's preferences. These are kept in their own file, separate from runs, so they're the same every time the game
// starts. The file is written by Update about a second after anything changes, so nothing has to ask for it to be saved.
//
// To change them from code, set them and call Apply in the same frame, because Update copies the video settings back from
// the renderer and window. That's how it picks up changes from their own console commands, and from resizing the window.
//
// To add a setting: add it here, to IsSameAs, and to reading and writing the file. Files from before it existed use the default.
//
struct UserSettings
{
	void Startup(); // After the renderer, window and dev console
	void Update(float deltaSeconds);
	void Shutdown();

	void Apply(); // Fires the "UserSettingsChanged" event
	bool IsSameAs(UserSettings const& other) const;

	// The renderer is made before Startup reads the file, so this reads just the backend from it. A -renderer=<name>
	// command line argument wins over the file.
	static RendererBackend ReadRendererBackendEarly();

	// Video
	bool m_isMSAAOn = false;
	bool m_isVSyncOn = false;
	int m_maxFPS = 60; // 0 means no cap
	WindowMode m_windowMode = WindowMode::Borderless;
	IntVec2 m_windowedResolution = IntVec2(500, 500);
	RendererBackend m_rendererBackend = RendererBackend::Default; // Takes effect on restart; may differ from the one running

	// Audio
	bool m_isMusicOn = false;
	float m_musicVolume = 0.05f; // 0 to 1
	float m_sfxVolume = 0.5f; // 0 to 1

	// Game
	bool m_isAutoSaveOn = true; // When the game pauses, and every so often while playing. Leaving for the main menu always saves
	bool m_isCombatTextOn = true; // Damage numbers
	bool m_isAutoOpenModifiersOn = true; // Levelling up opens the modifier choices, instead of waiting for its key

	// Controls
	KeyBindings m_keyBindings;
};
