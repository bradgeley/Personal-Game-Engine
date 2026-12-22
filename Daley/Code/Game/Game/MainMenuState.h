// Bradley Christensen - 2022-2026
#pragma once
#include "GameState.h"
#include "SettingsMenu.h"
#include "Engine/Assets/AssetID.h"
#include "Engine/UI/UIContext.h"
#include <optional>
#include <string>



enum class GameMode;



//----------------------------------------------------------------------------------------------------------------------
class MainMenuState : public GameState
{
public:

	MainMenuState();

	virtual void Enter(NamedProperties const& props) override;
	virtual void Exit(NamedProperties const& props) override;
	virtual void Update(float deltaSeconds) override;
	virtual void Render() const override;

	// Dev console commands, only available on the main menu. Each takes a seed and starts a run with it.
	static bool StartSeededEndless(NamedProperties& args);
	static bool StartSeededRun(NamedProperties& args); // Journey (mission based)
	static bool StartSeededMap(NamedProperties& args); // Endless, on a picked biome and map

private:

	void UpdateMenu();
	void UpdateConfirmNewRun();
	void StartOrConfirmNewRun(GameMode mode);
	void UpdateSettings();
	void AddBackground();

private:

	UIContext m_ui;
	AssetID m_backgroundSheet = AssetID::Invalid; // Temp art
	AssetID m_buttonSheet = AssetID::Invalid;
	std::optional<GameMode> m_savedGameMode; // Empty if there's nothing to continue
	std::string m_versionText; // "v0.0.5.753", see GameVersion.h
	bool m_isSaveOutOfDate = false; // There's a save, but from an older version of the game, so it can't be continued
	std::optional<GameMode> m_newRunToConfirm; // While asking whether to overwrite the save with a new run in this mode
	bool m_isSettingsOpen = false;
	SettingsMenuState m_settingsMenu;
};
