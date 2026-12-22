// Bradley Christensen - 2022-2026
#pragma once
#include "InputUtils.h"
#include "Engine/Math/Vec2.h"
#include <bitset>
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
enum class InputEventType : uint8_t
{
    KeyPressed,
    KeyReleased,
    MouseButtonPressed,
    MouseButtonReleased,
};



//----------------------------------------------------------------------------------------------------------------------
// Input Event
//
// One press or release. Has the same functions as InputSystem, but they answer for the moment it happened, not for
// the whole frame. See InputSystem::GetFrameEvents.
//
class InputEvent
{
public:

    InputEvent(InputEventType type, int code, std::bitset<MAX_INPUT_KEYS> const& keysDown, std::bitset<MAX_INPUT_MOUSE_BUTTONS> const& mouseButtonsDown, Vec2 const& mouseClientRelativePosition);

    bool IsKeyDown(int keyCode) const;
    bool WasKeyJustPressed(int keyCode) const;
    bool WasKeyJustReleased(int keyCode) const;
    bool IsKeyDown(KeyCode keyCode) const;
    bool WasKeyJustPressed(KeyCode keyCode) const;
    bool WasKeyJustReleased(KeyCode keyCode) const;
    int GetKeyJustPressed() const; // Key code, or 0 if this isn't a key press

    bool IsMouseButtonDown(int mouseButton) const;
    bool WasMouseButtonJustPressed(int mouseButton) const;
    bool WasMouseButtonJustReleased(int mouseButton) const;

    Vec2 GetMouseClientRelativePosition() const;

private:

    InputEventType m_type = InputEventType::KeyPressed;
    int m_code = -1; // Key code or mouse button, depending on the type

    // As of right after this event
    std::bitset<MAX_INPUT_KEYS> m_keysDown;
    std::bitset<MAX_INPUT_MOUSE_BUTTONS> m_mouseButtonsDown;
    Vec2 m_mouseClientRelativePosition = Vec2::ZeroVector;
};
