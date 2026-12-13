// Bradley Christensen - 2022-2026
#include "Engine/Input/KeyButtonState.h"



//----------------------------------------------------------------------------------------------------------------------
bool KeyButtonState::IsPressed() const
{
	return m_isPressed;
}



//----------------------------------------------------------------------------------------------------------------------
bool KeyButtonState::WasJustPressed() const
{
	return m_wasJustPressed;
}



//----------------------------------------------------------------------------------------------------------------------
bool KeyButtonState::WasJustReleased() const
{
	return m_wasJustReleased;
}



//----------------------------------------------------------------------------------------------------------------------
void KeyButtonState::Reset()
{
	m_isPressed = false;
	m_wasJustPressed = false;
	m_wasJustReleased = false;
}



//----------------------------------------------------------------------------------------------------------------------
void KeyButtonState::Press()
{
	if (!m_isPressed) // Holding a key sends repeated presses
	{
		m_wasJustPressed = true;
	}
	m_isPressed = true;
}



//----------------------------------------------------------------------------------------------------------------------
void KeyButtonState::Release()
{
	if (m_isPressed)
	{
		m_wasJustReleased = true;
	}
	m_isPressed = false;
}



//----------------------------------------------------------------------------------------------------------------------
void KeyButtonState::OnNextFrame()
{
	m_wasJustPressed = false;
	m_wasJustReleased = false;
}
