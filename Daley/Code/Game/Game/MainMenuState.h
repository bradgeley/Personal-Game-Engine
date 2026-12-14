// Bradley Christensen - 2022-2026
#pragma once
#include "GameState.h"
#include "Engine/UI/UIContext.h"



//----------------------------------------------------------------------------------------------------------------------
class MainMenuState : public GameState
{
public:

	MainMenuState();

	virtual void Enter(NamedProperties const& props) override;
	virtual void Exit(NamedProperties const& props) override;
	virtual void Update(float deltaSeconds) override;
	virtual void Render() const override;

	// Dev console commands, only available on the main menu. Both take a seed and start a run with it.
	static bool StartSeededEndless(NamedProperties& args);
	static bool StartSeededRun(NamedProperties& args); // Journey (mission based)

private:

	void UpdateMenu();
	void UpdateSettings();

private:

	UIContext m_ui;
	bool m_hasSave = false;
	bool m_isSettingsOpen = false;
};
