// Bradley Christensen - 2022-2026
#pragma once
#include "GameState.h"
#include "Engine/UI/UIContext.h"



//----------------------------------------------------------------------------------------------------------------------
class GameOverState : public GameState
{
public:

	GameOverState();

	void Exit(NamedProperties const& props) override;
	void Update(float deltaSeconds) override;
	void Render() const override;

private:

	UIContext m_ui;
};
