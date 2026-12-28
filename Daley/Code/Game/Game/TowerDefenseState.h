// Bradley Christensen - 2022-2026
#pragma once
#include "GameState.h"
#include "SaveGame.h"



class BinaryArchive;
class Clock;
struct NamedProperties; 



//----------------------------------------------------------------------------------------------------------------------
class TowerDefenseState : public GameState
{
public:

	TowerDefenseState();

	void Enter(NamedProperties const& props) override;
	void Exit(NamedProperties const& props) override;
	void Update(float deltaSeconds) override;
	void Render() const override;

protected:

	void StartGame(NamedProperties const& inProps);
	void StartSavedGame(BinaryArchive& saveArchive);
	void UpdateAutoSave(float deltaSeconds);
	void HandleSaveRequest();
	void UpdateSaveMessage();
	void ApplyChangedSettings();
	bool IsMissionOver() const;
	void DeleteSaveAfterDefeat();
	void ShutdownGame();
	void ConfigureECS();

	static bool Win(NamedProperties& props);
	static bool Lose(NamedProperties& props);
	static bool Restart(NamedProperties& props);
	static bool SaveCommand(NamedProperties& args); // The save happens in HandleSaveRequest, once the frame is over

	bool TimeDilation(NamedProperties& args);

private:

	bool m_deletedSaveAfterDefeat = false;
	bool m_wasPausedLastFrame = true; // Starts true so a mission that starts paused doesn't auto save
	float m_secondsUntilAutoSave = SaveGame::s_secondsBetweenAutoSaves;
};