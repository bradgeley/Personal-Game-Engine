// Bradley Christensen - 2022-2026
#pragma once
#include "InputEvent.h"
#include "InputUtils.h"
#include "KeyButtonState.h"
#include "Engine/Core/EngineSubsystem.h"
#include "Engine/Events/EventDelegate.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/Vec2.h"
#include <vector>



struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
// THE Input System
//
extern class InputSystem* g_input;



//----------------------------------------------------------------------------------------------------------------------
struct InputSystemConfig
{
    
};



//----------------------------------------------------------------------------------------------------------------------
// Input System
//
class InputSystem : public EngineSubsystem
{
public:
    
    explicit InputSystem(InputSystemConfig const& config);
	virtual ~InputSystem() override;
    
    void Startup() override;
    void BeginFrame() override;
    void Update(float deltaSeconds) override;
    void EndFrame() override;
    void Shutdown() override;

    // Every press and release this frame, in order. Loop over these instead of using the functions below when the order,
    // repeats, or the mouse position of each one matters. On a slow frame there can be several.
    std::vector<InputEvent> const& GetFrameEvents() const;

    bool IsValidKey(int key) const;
    bool IsKeyDown(int keyCode) const;
    bool WasKeyJustPressed(int keyCode) const;
    bool WasKeyJustReleased(int keyCode) const;
    bool IsKeyDown(KeyCode keyCode) const;
    bool WasKeyJustPressed(KeyCode keyCode) const;
    bool WasKeyJustReleased(KeyCode keyCode) const;

    bool IsValidMouseButton(int mouseButton) const;
    bool IsMouseButtonDown(int mouseButton) const;
    bool WasMouseButtonJustPressed(int mouseButton) const;
    bool WasMouseButtonJustReleased(int mouseButton) const;
    int GetMouseWheelChange() const;
    
    IntVec2	GetMouseClientPosition() const;
    Vec2 GetMouseClientRelativePosition() const;
    Vec2 GetMouseClientCenterRelativePosition() const;
	Vec2 GetMouseViewportRelativePosition(float letterboxedViewportAspect) const;

private:

    // Event Handlers
    bool HandleChar(NamedProperties& args);
    bool HandleKeyDown(NamedProperties& args);
    bool HandleKeyUp(NamedProperties& args);
    bool HandleMouseButtonDown(NamedProperties& args);
    bool HandleMouseButtonUp(NamedProperties& args);
    bool HandleMouseWheel(NamedProperties& args);
    bool HandleFocusChanged(NamedProperties& args);

    void PressKey(int key, Vec2 const& mousePosition);
    void ReleaseKey(int key, Vec2 const& mousePosition);
    void PressMouseButton(int mouseButton, Vec2 const& mousePosition);
    void ReleaseMouseButton(int mouseButton, Vec2 const& mousePosition);
    void AddFrameEvent(InputEventType type, int code, Vec2 const& mousePosition);

    void CacheMouseClientPosition();
    void CacheMouseClientRelativePosition();

public:

    // Input events
    EventDelegate m_mouseButtonDownEvent;
    EventDelegate m_mouseButtonUpEvent;
    EventDelegate m_charInputEvent;
    EventDelegate m_keyDownEvent;
    EventDelegate m_keyUpEvent;
    EventDelegate m_mouseWheelEvent;
    EventDelegate m_mouseWheelUpEvent;
    EventDelegate m_mouseWheelDownEvent;

private:

    InputSystemConfig const m_config;

    std::vector<InputEvent> m_frameEvents;

    // Keys
    KeyButtonState m_keyStates[MAX_INPUT_KEYS];

    // Mouse
    KeyButtonState m_mouseButtonStates[MAX_INPUT_MOUSE_BUTTONS];
    int m_frameMouseWheelChange                     = 0;
	float m_timeOfLastMouseClick                    = -1.f;
	IntVec2 m_cachedMouseClientPosition             = IntVec2::ZeroVector;
	Vec2 m_cachedMouseClientRelativePosition        = Vec2::ZeroVector;
};




