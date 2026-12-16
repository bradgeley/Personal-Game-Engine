// Bradley Christensen - 2022-2026
#include "EmscriptenWindow.h"

#if defined(__EMSCRIPTEN__)

#include "Engine/Core/EngineCommon.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Input/InputUtils.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Renderer.h"
#include <emscripten.h>
#include <emscripten/html5.h>
#include <cmath>
#include <cstring>



//----------------------------------------------------------------------------------------------------------------------
static char const* CANVAS_SELECTOR = "#canvas";

static Name s_previousModeName = "PreviousMode";
static Name s_windowName = "Window";
static Name s_modeName = "Mode";
static Name s_hasFocusName = "HasFocus";
static Name s_charName = "Char";
static Name s_keyName = "Key";
static Name s_mouseButtonName = "MouseButton";
static Name s_wheelChangeName = "WheelChange";
static Name s_mousePositionName = "MousePosition";



//----------------------------------------------------------------------------------------------------------------------
// Browser keyCodes match Windows virtual key codes for nearly every key. Firefox differs for a few punctuation keys.
//
static int GetVirtualKeyCode(EmscriptenKeyboardEvent const* keyEvent)
{
    int keyCode = (int) keyEvent->keyCode;
    switch (keyCode)
    {
        case 173:   return (int) KeyCode::Minus;    // Firefox '-'
        case 61:    return (int) KeyCode::Plus;     // Firefox '='
        case 59:    return 186;                     // Firefox ';'
        default:    return keyCode;
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Keys the browser keeps: reload, fullscreen, dev tools, and anything with Ctrl/Cmd except Ctrl+V (pasting into the dev console)
//
static bool ShouldBrowserHandleKey(EmscriptenKeyboardEvent const* keyEvent, int virtualKeyCode)
{
    if (virtualKeyCode == 116 || virtualKeyCode == 122 || virtualKeyCode == 123) // F5, F11, F12
    {
        return true;
    }
    if (keyEvent->metaKey)
    {
        return true;
    }
    if (keyEvent->ctrlKey && virtualKeyCode != 'V')
    {
        return virtualKeyCode == 'R' || virtualKeyCode == 'W' || virtualKeyCode == 'T';
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool OnKeyDown(int eventType, EmscriptenKeyboardEvent const* keyEvent, void* userData)
{
    UNUSED(eventType);
    EmscriptenWindow* window = static_cast<EmscriptenWindow*>(userData);
    int virtualKeyCode = GetVirtualKeyCode(keyEvent);

    NamedProperties keyArgs;
    keyArgs.Set(s_keyName, virtualKeyCode);
    keyArgs.Set(s_mousePositionName, window->GetMouseClientRelativePosition());
    window->m_keyDownEvent.Broadcast(keyArgs);

    // Typed characters (WM_CHAR on Windows): single printable ASCII keys only
    bool isPrintable = keyEvent->key[0] != 0 && keyEvent->key[1] == 0 && keyEvent->key[0] >= 32 && keyEvent->key[0] < 127;
    if (isPrintable && !keyEvent->ctrlKey && !keyEvent->metaKey && !keyEvent->altKey)
    {
        NamedProperties charArgs;
        charArgs.Set(s_charName, (int) keyEvent->key[0]);
        window->m_charInputEvent.Broadcast(charArgs);
    }

    return !ShouldBrowserHandleKey(keyEvent, virtualKeyCode);
}



//----------------------------------------------------------------------------------------------------------------------
static bool OnKeyUp(int eventType, EmscriptenKeyboardEvent const* keyEvent, void* userData)
{
    UNUSED(eventType);
    EmscriptenWindow* window = static_cast<EmscriptenWindow*>(userData);
    int virtualKeyCode = GetVirtualKeyCode(keyEvent);

    NamedProperties keyArgs;
    keyArgs.Set(s_keyName, virtualKeyCode);
    keyArgs.Set(s_mousePositionName, window->GetMouseClientRelativePosition());
    window->m_keyUpEvent.Broadcast(keyArgs);

    return !ShouldBrowserHandleKey(keyEvent, virtualKeyCode);
}



//----------------------------------------------------------------------------------------------------------------------
// DOM buttons are 0 left, 1 middle, 2 right. The engine uses 0 left, 1 right, 2 middle.
//
static int GetEngineMouseButton(unsigned short domButton)
{
    switch (domButton)
    {
        case 0:     return 0;
        case 1:     return 2;
        case 2:     return 1;
        default:    return -1;
    }
}



//----------------------------------------------------------------------------------------------------------------------
static bool OnMouseMove(int eventType, EmscriptenMouseEvent const* mouseEvent, void* userData)
{
    UNUSED(eventType);
    EmscriptenWindow* window = static_cast<EmscriptenWindow*>(userData);
    window->SetMouseCssPosition((double) mouseEvent->clientX, (double) mouseEvent->clientY);
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool OnMouseDown(int eventType, EmscriptenMouseEvent const* mouseEvent, void* userData)
{
    UNUSED(eventType);
    EmscriptenWindow* window = static_cast<EmscriptenWindow*>(userData);
    window->SetMouseCssPosition((double) mouseEvent->clientX, (double) mouseEvent->clientY);
    window->GiveFocus();

    int mouseButton = GetEngineMouseButton(mouseEvent->button);
    if (mouseButton < 0)
    {
        return false;
    }

    NamedProperties args;
    args.Set(s_mouseButtonName, mouseButton);
    args.Set(s_mousePositionName, window->CssToRelativePosition((double) mouseEvent->clientX, (double) mouseEvent->clientY));
    window->m_mouseButtonDownEvent.Broadcast(args);
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Registered on the page window, not the canvas, so releasing a button outside the canvas still sends the button up
//
static bool OnMouseUp(int eventType, EmscriptenMouseEvent const* mouseEvent, void* userData)
{
    UNUSED(eventType);
    EmscriptenWindow* window = static_cast<EmscriptenWindow*>(userData);
    window->SetMouseCssPosition((double) mouseEvent->clientX, (double) mouseEvent->clientY);

    int mouseButton = GetEngineMouseButton(mouseEvent->button);
    if (mouseButton < 0)
    {
        return false;
    }

    NamedProperties args;
    args.Set(s_mouseButtonName, mouseButton);
    args.Set(s_mousePositionName, window->CssToRelativePosition((double) mouseEvent->clientX, (double) mouseEvent->clientY));
    window->m_mouseButtonUpEvent.Broadcast(args);
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool OnWheel(int eventType, EmscriptenWheelEvent const* wheelEvent, void* userData)
{
    UNUSED(eventType);
    EmscriptenWindow* window = static_cast<EmscriptenWindow*>(userData);
    if (wheelEvent->deltaY == 0.0)
    {
        return true;
    }

    // DOM deltaY is positive scrolling down (toward the user). Windows wheel deltas are positive scrolling up.
    NamedProperties args;
    args.Set(s_wheelChangeName, (wheelEvent->deltaY < 0.0) ? 1 : -1);
    window->m_mouseWheelEvent.Broadcast(args);
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
static bool OnFocus(int eventType, EmscriptenFocusEvent const* focusEvent, void* userData)
{
    UNUSED(focusEvent);
    EmscriptenWindow* window = static_cast<EmscriptenWindow*>(userData);
    window->SetHasFocus(eventType == EMSCRIPTEN_EVENT_FOCUS);
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
EmscriptenWindow::EmscriptenWindow(WindowConfig const& config) : Window(config)
{
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::BeginFrame()
{
    Window::BeginFrame();

    // Polled instead of a resize callback: also catches the page zoom or monitor DPI changing
    IntVec2 canvasSize = GetCanvasPixelSize();
    if (canvasSize != m_actualResolution && canvasSize.x > 0 && canvasSize.y > 0)
    {
        emscripten_set_canvas_element_size(CANVAS_SELECTOR, canvasSize.x, canvasSize.y);
        HandleWindowResolutionChanged(canvasSize.x, canvasSize.y);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::Shutdown()
{
    Window::Shutdown();

    UnregisterBrowserCallbacks();
    m_isMade = false;
}



//----------------------------------------------------------------------------------------------------------------------
bool EmscriptenWindow::IsValid() const
{
    return m_isMade;
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::SetWindowTitle(std::string const& newTitle)
{
    UNUSED(newTitle);
    // The tab keeps the game's name instead of the debug title (focus, resolution, mode)
    emscripten_set_window_title(m_config.m_windowTitle.c_str());
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::Minimize()
{
    // Pages can't minimize the browser
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 EmscriptenWindow::GetDesiredWindowResolution() const
{
    return GetCanvasPixelSize();
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 EmscriptenWindow::GetMouseClientPosition(bool originBottomLeft) const
{
    double cssWidth = 0.0;
    double cssHeight = 0.0;
    emscripten_get_element_css_size(CANVAS_SELECTOR, &cssWidth, &cssHeight);
    if (cssWidth <= 0.0 || cssHeight <= 0.0)
    {
        return IntVec2::ZeroVector;
    }

    // CSS pixels to canvas pixels
    double scaleX = (double) m_actualResolution.x / cssWidth;
    double scaleY = (double) m_actualResolution.y / cssHeight;
    int x = (int) (m_mouseCssX * scaleX);
    int y = (int) (m_mouseCssY * scaleY);
    if (originBottomLeft)
    {
        y = m_actualResolution.y - y;
    }
    return IntVec2(x, y);
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 EmscriptenWindow::GetMouseClientRelativePosition(bool originBottomLeft) const
{
    Vec2 relativePosition = CssToRelativePosition(m_mouseCssX, m_mouseCssY);
    if (!originBottomLeft)
    {
        relativePosition.y = 1.f - relativePosition.y;
    }
    return relativePosition;
}



//----------------------------------------------------------------------------------------------------------------------
bool EmscriptenWindow::GiveFocus()
{
    EM_ASM({
        var canvas = document.querySelector(UTF8ToString($0));
        if (canvas && document.activeElement !== canvas)
        {
            canvas.focus();
        }
    }, CANVAS_SELECTOR);
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::RefreshWindowSize()
{
    IntVec2 canvasSize = GetCanvasPixelSize();
    emscripten_set_canvas_element_size(CANVAS_SELECTOR, canvasSize.x, canvasSize.y);
    HandleWindowResolutionChanged(canvasSize.x, canvasSize.y);
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::HandleManualMove()
{
    // The canvas doesn't move
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::SetMouseCssPosition(double cssX, double cssY)
{
    m_mouseCssX = cssX;
    m_mouseCssY = cssY;
}



//----------------------------------------------------------------------------------------------------------------------
// The canvas fills the page from its top left, so page client coordinates are canvas CSS coordinates
//
Vec2 EmscriptenWindow::CssToRelativePosition(double cssX, double cssY) const
{
    double cssWidth = 0.0;
    double cssHeight = 0.0;
    emscripten_get_element_css_size(CANVAS_SELECTOR, &cssWidth, &cssHeight);
    if (cssWidth <= 0.0 || cssHeight <= 0.0)
    {
        return Vec2::ZeroVector;
    }

    float relativeX = (float) (cssX / cssWidth);
    float relativeY = 1.f - (float) (cssY / cssHeight); // Origin bottom left
    return Vec2(relativeX, relativeY);
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::MakeWindow()
{
    IntVec2 canvasSize = GetCanvasPixelSize();
    if (canvasSize.x <= 0 || canvasSize.y <= 0)
    {
        canvasSize = m_userSettings.m_windowedResolution;
    }
    emscripten_set_canvas_element_size(CANVAS_SELECTOR, canvasSize.x, canvasSize.y);
    m_actualResolution = canvasSize;

    m_renderTargetID = g_renderer->MakeSwapchainRenderTarget((void*) CANVAS_SELECTOR, canvasSize);
    ASSERT_OR_DIE(m_renderTargetID != RendererUtils::InvalidID, "Failed to make the canvas render target.");

    RegisterBrowserCallbacks();
    m_isMade = true;

    m_hasFocus = EM_ASM_INT({ return document.hasFocus() ? 1 : 0; }) != 0;
    RefreshWindowTitle();
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::RegisterBrowserCallbacks()
{
    char const* windowTarget = EMSCRIPTEN_EVENT_TARGET_WINDOW;

    // Keys go to the page window, so they work whatever element has focus
    emscripten_set_keydown_callback(windowTarget, this, true, OnKeyDown);
    emscripten_set_keyup_callback(windowTarget, this, true, OnKeyUp);

    emscripten_set_mousedown_callback(CANVAS_SELECTOR, this, true, OnMouseDown);
    emscripten_set_mouseup_callback(windowTarget, this, true, OnMouseUp);
    emscripten_set_mousemove_callback(windowTarget, this, true, OnMouseMove);
    emscripten_set_wheel_callback(CANVAS_SELECTOR, this, true, OnWheel);

    emscripten_set_focus_callback(windowTarget, this, true, OnFocus);
    emscripten_set_blur_callback(windowTarget, this, true, OnFocus);
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::UnregisterBrowserCallbacks()
{
    char const* windowTarget = EMSCRIPTEN_EVENT_TARGET_WINDOW;

    emscripten_set_keydown_callback(windowTarget, nullptr, true, nullptr);
    emscripten_set_keyup_callback(windowTarget, nullptr, true, nullptr);
    emscripten_set_mousedown_callback(CANVAS_SELECTOR, nullptr, true, nullptr);
    emscripten_set_mouseup_callback(windowTarget, nullptr, true, nullptr);
    emscripten_set_mousemove_callback(windowTarget, nullptr, true, nullptr);
    emscripten_set_wheel_callback(CANVAS_SELECTOR, nullptr, true, nullptr);
    emscripten_set_focus_callback(windowTarget, nullptr, true, nullptr);
    emscripten_set_blur_callback(windowTarget, nullptr, true, nullptr);
}



//----------------------------------------------------------------------------------------------------------------------
// The canvas's displayed size in device pixels, so it renders sharp on high DPI screens
//
IntVec2 EmscriptenWindow::GetCanvasPixelSize() const
{
    double cssWidth = 0.0;
    double cssHeight = 0.0;
    emscripten_get_element_css_size(CANVAS_SELECTOR, &cssWidth, &cssHeight);
    double pixelRatio = emscripten_get_device_pixel_ratio();
    int width = (int) std::lround(cssWidth * pixelRatio);
    int height = (int) std::lround(cssHeight * pixelRatio);
    return IntVec2(width, height);
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::WindowModeChanged(WindowMode previousMode)
{
    if (IsFullscreen())
    {
        // Deferred until the next input event handler if not in one now: browsers only allow fullscreen from user input
        EmscriptenFullscreenStrategy strategy;
        memset(&strategy, 0, sizeof(strategy));
        strategy.scaleMode = EMSCRIPTEN_FULLSCREEN_SCALE_STRETCH;
        strategy.canvasResolutionScaleMode = EMSCRIPTEN_FULLSCREEN_CANVAS_SCALE_HIDEF;
        strategy.filteringMode = EMSCRIPTEN_FULLSCREEN_FILTERING_DEFAULT;
        emscripten_request_fullscreen_strategy(CANVAS_SELECTOR, 1, &strategy);
    }
    else if (previousMode == WindowMode::Fullscreen)
    {
        emscripten_exit_fullscreen();
    }

    RefreshWindowSize();

    NamedProperties args;
    args.Set(s_previousModeName, previousMode);
    args.Set(s_windowName, (Window*) this);
    args.Set(s_modeName, m_userSettings.m_windowMode);
    m_windowModeChanged.Broadcast(args);
}



//----------------------------------------------------------------------------------------------------------------------
void EmscriptenWindow::WindowFocusChanged()
{
    NamedProperties args;
    args.Set(s_hasFocusName, HasFocus());
    args.Set(s_windowName, (Window*) this);
    m_focusChanged.Broadcast(args);
}

#endif // __EMSCRIPTEN__
