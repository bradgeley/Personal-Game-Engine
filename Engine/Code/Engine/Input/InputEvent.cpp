// Bradley Christensen - 2022-2026
#include "InputEvent.h"



//----------------------------------------------------------------------------------------------------------------------
InputEvent::InputEvent(InputEventType type, int code, std::bitset<MAX_INPUT_KEYS> const& keysDown, std::bitset<MAX_INPUT_MOUSE_BUTTONS> const& mouseButtonsDown, Vec2 const& mouseClientRelativePosition)
    : m_type(type), m_code(code), m_keysDown(keysDown), m_mouseButtonsDown(mouseButtonsDown), m_mouseClientRelativePosition(mouseClientRelativePosition)
{
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::IsKeyDown(int keyCode) const
{
    return keyCode >= 0 && keyCode < MAX_INPUT_KEYS && m_keysDown[keyCode];
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::WasKeyJustPressed(int keyCode) const
{
    return m_type == InputEventType::KeyPressed && m_code == keyCode;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::WasKeyJustReleased(int keyCode) const
{
    return m_type == InputEventType::KeyReleased && m_code == keyCode;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::IsKeyDown(KeyCode keyCode) const
{
    return IsKeyDown((int) keyCode);
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::WasKeyJustPressed(KeyCode keyCode) const
{
    return WasKeyJustPressed((int) keyCode);
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::WasKeyJustReleased(KeyCode keyCode) const
{
    return WasKeyJustReleased((int) keyCode);
}



//----------------------------------------------------------------------------------------------------------------------
int InputEvent::GetKeyJustPressed() const
{
    return m_type == InputEventType::KeyPressed ? m_code : 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::IsMouseButtonDown(int mouseButton) const
{
    return mouseButton >= 0 && mouseButton < MAX_INPUT_MOUSE_BUTTONS && m_mouseButtonsDown[mouseButton];
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::WasMouseButtonJustPressed(int mouseButton) const
{
    return m_type == InputEventType::MouseButtonPressed && m_code == mouseButton;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputEvent::WasMouseButtonJustReleased(int mouseButton) const
{
    return m_type == InputEventType::MouseButtonReleased && m_code == mouseButton;
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 InputEvent::GetMouseClientRelativePosition() const
{
    return m_mouseClientRelativePosition;
}
