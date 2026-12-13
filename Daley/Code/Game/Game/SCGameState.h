// Bradley Christensen - 2022-2025
#pragma once
#include <string>



class GameState;



//----------------------------------------------------------------------------------------------------------------------
class SCGameState
{
public:

	GameState* m_gameState = nullptr;
	std::string m_requestedSaveFilepath; // TowerDefenseState saves here once the frame is over, then clears it
};