// Bradley Christensen - 2022-2026
#include "InputSystem.h"
#include "Engine/Core/EngineCommon.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Window/Window.h"
#include "Engine/Math/MathUtils.h"



//----------------------------------------------------------------------------------------------------------------------
// THE Input System
//
InputSystem* g_input = nullptr;



//----------------------------------------------------------------------------------------------------------------------
static Name s_mousePositionName = "MousePosition";



//----------------------------------------------------------------------------------------------------------------------
InputSystem::InputSystem(InputSystemConfig const& config) : EngineSubsystem("InputSystem"), m_config(config)
{
}



//----------------------------------------------------------------------------------------------------------------------
InputSystem::~InputSystem()
{
	g_input = nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::Startup()
{
    g_window->m_charInputEvent.SubscribeMethod(this, &InputSystem::HandleChar);
    g_window->m_keyDownEvent.SubscribeMethod(this, &InputSystem::HandleKeyDown);
    g_window->m_keyUpEvent.SubscribeMethod(this, &InputSystem::HandleKeyUp);
    g_window->m_mouseButtonDownEvent.SubscribeMethod(this, &InputSystem::HandleMouseButtonDown);
    g_window->m_mouseButtonUpEvent.SubscribeMethod(this, &InputSystem::HandleMouseButtonUp);
    g_window->m_mouseWheelEvent.SubscribeMethod(this, &InputSystem::HandleMouseWheel);
    g_window->m_focusChanged.SubscribeMethod(this, &InputSystem::HandleFocusChanged);
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::BeginFrame()
{
    
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::Update(float deltaSeconds)
{
    UNUSED(deltaSeconds)

    CacheMouseClientPosition();
    CacheMouseClientRelativePosition();
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::EndFrame()
{
    for (auto& key : m_keyStates)
    {
        key.OnNextFrame();
    }
    for (auto& mouseBtn : m_mouseButtonStates)
    {
        mouseBtn.OnNextFrame();
    }
    m_frameMouseWheelChange = 0;
    m_frameEvents.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::Shutdown()
{
    g_window->m_charInputEvent.UnsubscribeMethod(this, &InputSystem::HandleChar);
    g_window->m_keyDownEvent.UnsubscribeMethod(this, &InputSystem::HandleKeyDown);
    g_window->m_keyUpEvent.UnsubscribeMethod(this, &InputSystem::HandleKeyUp);
    g_window->m_mouseButtonDownEvent.UnsubscribeMethod(this, &InputSystem::HandleMouseButtonDown);
    g_window->m_mouseButtonUpEvent.UnsubscribeMethod(this, &InputSystem::HandleMouseButtonUp);
    g_window->m_mouseWheelEvent.UnsubscribeMethod(this, &InputSystem::HandleMouseWheel);
    g_window->m_focusChanged.UnsubscribeMethod(this, &InputSystem::HandleFocusChanged);
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::HandleFocusChanged(NamedProperties& args)
{
    static Name s_hasFocusName = "HasFocus";

    // Once the window loses focus it stops getting key/button up messages, so anything held while alt-tabbing away
    // would stay down until pressed again. Release everything instead.
    bool hasFocus = args.Get(s_hasFocusName, true);
    if (!hasFocus)
    {
        for (int key = 0; key < MAX_INPUT_KEYS; ++key)
        {
            ReleaseKey(key, m_cachedMouseClientRelativePosition);
        }
        for (int mouseButton = 0; mouseButton < MAX_INPUT_MOUSE_BUTTONS; ++mouseButton)
        {
            ReleaseMouseButton(mouseButton, m_cachedMouseClientRelativePosition);
        }
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::PressKey(int key, Vec2 const& mousePosition)
{
    bool isRepeat = m_keyStates[key].IsPressed(); // Holding a key sends repeated presses
    m_keyStates[key].Press();
    if (!isRepeat)
    {
        AddFrameEvent(InputEventType::KeyPressed, key, mousePosition);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::ReleaseKey(int key, Vec2 const& mousePosition)
{
    bool wasDown = m_keyStates[key].IsPressed();
    m_keyStates[key].Release();
    if (wasDown)
    {
        AddFrameEvent(InputEventType::KeyReleased, key, mousePosition);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::PressMouseButton(int mouseButton, Vec2 const& mousePosition)
{
    bool wasDown = m_mouseButtonStates[mouseButton].IsPressed();
    m_mouseButtonStates[mouseButton].Press();
    if (!wasDown)
    {
        AddFrameEvent(InputEventType::MouseButtonPressed, mouseButton, mousePosition);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::ReleaseMouseButton(int mouseButton, Vec2 const& mousePosition)
{
    bool wasDown = m_mouseButtonStates[mouseButton].IsPressed();
    m_mouseButtonStates[mouseButton].Release();
    if (wasDown)
    {
        AddFrameEvent(InputEventType::MouseButtonReleased, mouseButton, mousePosition);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::AddFrameEvent(InputEventType type, int code, Vec2 const& mousePosition)
{
    std::bitset<MAX_INPUT_KEYS> keysDown;
    for (int key = 0; key < MAX_INPUT_KEYS; ++key)
    {
        keysDown[key] = m_keyStates[key].IsPressed();
    }

    std::bitset<MAX_INPUT_MOUSE_BUTTONS> mouseButtonsDown;
    for (int mouseButton = 0; mouseButton < MAX_INPUT_MOUSE_BUTTONS; ++mouseButton)
    {
        mouseButtonsDown[mouseButton] = m_mouseButtonStates[mouseButton].IsPressed();
    }

    m_frameEvents.emplace_back(type, code, keysDown, mouseButtonsDown, mousePosition);
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<InputEvent> const& InputSystem::GetFrameEvents() const
{
    return m_frameEvents;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::IsValidKey(int key) const
{
    return (key >= 0 && key < MAX_INPUT_KEYS);
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::IsKeyDown(int keyCode) const
{
    if (IsValidKey(keyCode))
    {
        return m_keyStates[keyCode].IsPressed();
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::WasKeyJustPressed(int keyCode) const
{
    if (IsValidKey(keyCode))
    {
        return m_keyStates[keyCode].WasJustPressed();
    } 
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::WasKeyJustReleased(int keyCode) const
{
    if (IsValidKey(keyCode))
    {
        return m_keyStates[keyCode].WasJustReleased();
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::IsKeyDown(KeyCode keyCode) const
{
    return IsKeyDown((int)keyCode);
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::WasKeyJustPressed(KeyCode keyCode) const
{
    return WasKeyJustPressed((int)keyCode);
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::WasKeyJustReleased(KeyCode keyCode) const
{
    return WasKeyJustReleased((int)keyCode);
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::IsValidMouseButton(int mouseButton) const
{
    return (mouseButton >= 0 && mouseButton < MAX_INPUT_MOUSE_BUTTONS);
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::IsMouseButtonDown(int mouseButton) const
{
    if (IsValidMouseButton(mouseButton))
    {
        return m_mouseButtonStates[mouseButton].IsPressed();
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::WasMouseButtonJustPressed(int mouseButton) const
{
    if (IsValidMouseButton(mouseButton))
    {
        return m_mouseButtonStates[mouseButton].WasJustPressed();
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::WasMouseButtonJustReleased(int mouseButton) const
{
    if (IsValidMouseButton(mouseButton))
    {
        return m_mouseButtonStates[mouseButton].WasJustReleased();
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
int InputSystem::GetMouseWheelChange() const
{
    return m_frameMouseWheelChange;
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 InputSystem::GetMouseClientPosition() const
{
    return m_cachedMouseClientPosition;
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 InputSystem::GetMouseClientRelativePosition() const
{
    return m_cachedMouseClientRelativePosition;
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 InputSystem::GetMouseClientCenterRelativePosition() const
{
    Vec2 clientRelativePosition = GetMouseClientRelativePosition();
    Vec2 clientCenterRelativePosition;
    clientCenterRelativePosition.x = MathUtils::RangeMap(clientRelativePosition.x, 0.f, 1.f, -1.f, 1.f);
    clientCenterRelativePosition.y = MathUtils::RangeMap(clientRelativePosition.y, 0.f, 1.f, -1.f, 1.f);
    return clientCenterRelativePosition;

}



//----------------------------------------------------------------------------------------------------------------------
Vec2 InputSystem::GetMouseViewportRelativePosition(float letterboxedViewportAspect) const
{
    IntVec2 clientPos = GetMouseClientPosition();
    IntVec2 windowSize = g_window->GetActualWindowResolution();
    if (windowSize.x <= 0 || windowSize.y <= 0 || letterboxedViewportAspect <= 0.f)
    {
        // e.g. minimized window: avoid dividing by zero below (which returned inf/NaN positions)
        return Vec2::ZeroVector;
    }

    float windowAspect = windowSize.GetAspect();

    IntVec2 viewportDims;
    IntVec2 viewportOffset;
    if (windowAspect > letterboxedViewportAspect)
    {
        viewportDims.x = static_cast<int>((float) windowSize.y * letterboxedViewportAspect);
        viewportDims.y = windowSize.y;
        viewportOffset.x = (windowSize.x - viewportDims.x) / 2;
    }
    else
    {
        viewportDims.x = windowSize.x;
        viewportDims.y = static_cast<int>((float) windowSize.x / letterboxedViewportAspect);
        viewportOffset.y = (windowSize.y - viewportDims.y) / 2;
    }

    IntVec2 viewportMousePos = clientPos - viewportOffset;
    Vec2 viewportRelativeMousePos = Vec2((float) viewportMousePos.x / viewportDims.x, (float) viewportMousePos.y / viewportDims.y);

    return viewportRelativeMousePos;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::HandleChar(NamedProperties& args)
{
    static Name s_charName = "Char";

    if (!m_isEnabled)
    {
        return false;
    }
    
    int character = args.Get(s_charName, -1);
    if (IsValidKey(character))
    {
        // Don't touch m_keyStates here: it's indexed by virtual key codes, but this is a typed character (WM_CHAR), and
        // there's no matching "char up" to release it. e.g. typing 'p' (112) used to press VK_F1 (112) and leave it held.
        // Key states come from HandleKeyDown/HandleKeyUp only.
        m_charInputEvent.Broadcast(args);
        return true;
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::HandleKeyDown(NamedProperties& args)
{
    static Name s_keyName = "Key";

    if (!m_isEnabled)
    {
        return false;
    }

    int key = args.Get(s_keyName, -1);
    if (IsValidKey(key))
    {
        PressKey(key, args.Get(s_mousePositionName, m_cachedMouseClientRelativePosition));
        m_keyDownEvent.Broadcast(args);
        return true; 
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::HandleKeyUp(NamedProperties& args)
{
    static Name s_keyName = "Key";

    if (!m_isEnabled)
    {
        return false;
    }

    int key = args.Get(s_keyName, -1);
    if (IsValidKey(key))
    {
        ReleaseKey(key, args.Get(s_mousePositionName, m_cachedMouseClientRelativePosition));
        m_keyUpEvent.Broadcast(args);
        return true; 
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::HandleMouseButtonDown(NamedProperties& args)
{
    static Name s_mouseButtonName = "MouseButton";

    if (!m_isEnabled)
    {
        return false;
    }
    
    int mouseButton = args.Get(s_mouseButtonName, -1);
    if (IsValidMouseButton(mouseButton))
    {
        PressMouseButton(mouseButton, args.Get(s_mousePositionName, m_cachedMouseClientRelativePosition));
        m_mouseButtonDownEvent.Broadcast(args);
    }
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::HandleMouseButtonUp(NamedProperties& args)
{
    static Name s_mouseButtonName = "MouseButton";

    if (!m_isEnabled)
    {
        return false;
    }
    
    int mouseButton = args.Get(s_mouseButtonName, -1);
    if (IsValidMouseButton(mouseButton))
    {
        ReleaseMouseButton(mouseButton, args.Get(s_mousePositionName, m_cachedMouseClientRelativePosition));
        m_mouseButtonUpEvent.Broadcast(args);
    }
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool InputSystem::HandleMouseWheel(NamedProperties& args)
{
    static Name s_wheelChangeName = "WheelChange";

    if (!m_isEnabled)
    {
        return false;
        
    }
	// Accumulate: several wheel messages can arrive in one frame, and assigning kept only the last one
	int wheelChange = args.Get(s_wheelChangeName, 0);
	m_frameMouseWheelChange += wheelChange;
    m_mouseWheelEvent.Broadcast(args);

    if (wheelChange > 0)
    {
        m_mouseWheelUpEvent.Broadcast(args);
    }
    else if (wheelChange < 0)
    {
        m_mouseWheelDownEvent.Broadcast(args);
    }
    
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::CacheMouseClientPosition()
{
    m_cachedMouseClientPosition = g_window->GetMouseClientPosition();
}



//----------------------------------------------------------------------------------------------------------------------
void InputSystem::CacheMouseClientRelativePosition()
{
    m_cachedMouseClientRelativePosition = g_window->GetMouseClientRelativePosition();
}