// Bradley Christensen - 2022-2026
#pragma once
#include "GameState.h"
#include "Engine/UI/UIContext.h"



//----------------------------------------------------------------------------------------------------------------------
class GameOverState : public GameState
{
public:

	GameOverState();

	virtual void Exit(NamedProperties const& props) override;
	virtual void Update(float deltaSeconds) override;
	virtual void Render() const override;

private:

	UIContext m_ui;
};
