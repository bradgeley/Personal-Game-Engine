// Bradley Christensen - 2022-2026
#include "Window.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsole.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Renderer/Renderer.h"




//----------------------------------------------------------------------------------------------------------------------
// The main game window
//
Window* g_window = nullptr;



//----------------------------------------------------------------------------------------------------------------------
// Set while handling window messages, see MarkFrameStalledByUser
//
static bool s_wasFrameStalledByUser = false;



//----------------------------------------------------------------------------------------------------------------------
char const* GetWindowModeName(WindowMode mode)
{
    switch (mode)
    {
        case WindowMode::Windowed:      return "Windowed";
        case WindowMode::Fullscreen:    return "Fullscreen";
        case WindowMode::Borderless:    return "Borderless";
        default:                        return "Unknown";
    }
}



//----------------------------------------------------------------------------------------------------------------------
WindowMode GetWindowModeFromName(std::string const& name, WindowMode defaultMode)
{
    std::string lowerCaseName = StringUtils::GetToLower(name);
    for (int i = 0; i < static_cast<int>(WindowMode::Count); ++i)
    {
        WindowMode mode = static_cast<WindowMode>(i);
        if (lowerCaseName == StringUtils::GetToLower(GetWindowModeName(mode)))
        {
            return mode;
        }
    }
    return defaultMode;
}



//----------------------------------------------------------------------------------------------------------------------
Window::Window(WindowConfig const& config) : EngineSubsystem("Window"), m_config(config), m_userSettings(m_config.m_startupUserSettings)
{
}



//----------------------------------------------------------------------------------------------------------------------
void Window::Startup()
{
    if (this == g_window)
    {
        RegisterEvents();
    }

    MakeWindow();

    if (m_config.m_takeFocusWhenCreated)
    {
        GiveFocus();
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Window::Shutdown()
{
    if (this == g_window)
    {
        UnregisterEvents();
    }

    if (m_renderTargetID != RendererUtils::InvalidID)
    {
        // A swap chain can't be released while it's fullscreen. Do it now, since this can resize the render target. It does
        // nothing if the window isn't fullscreen.
        g_renderer->SetFullscreenState(m_renderTargetID, false);
    }

    g_renderer->ReleaseRenderTarget(m_renderTargetID);
    m_renderTargetID = RendererUtils::InvalidID;
}



//----------------------------------------------------------------------------------------------------------------------
int Window::GetWidth() const
{
    IntVec2 resolution = GetActualWindowResolution();
    return resolution.x;
}



//----------------------------------------------------------------------------------------------------------------------
int Window::GetHeight() const
{
    IntVec2 resolution = GetActualWindowResolution();
    return resolution.y;
}



//----------------------------------------------------------------------------------------------------------------------
float Window::GetAspect() const
{
    return (float) GetWidth() / (float) GetHeight();
}



//----------------------------------------------------------------------------------------------------------------------
WindowMode Window::GetCurrentWindowMode() const
{
    return m_userSettings.m_windowMode;
}



//----------------------------------------------------------------------------------------------------------------------
bool Window::IsFullscreen() const
{
    return (m_userSettings.m_windowMode == WindowMode::Fullscreen);
}



//----------------------------------------------------------------------------------------------------------------------
bool Window::IsBorderless() const
{
    return (m_userSettings.m_windowMode == WindowMode::Borderless);
}



//----------------------------------------------------------------------------------------------------------------------
bool Window::IsWindowed() const
{
    return (m_userSettings.m_windowMode == WindowMode::Windowed);
}



//----------------------------------------------------------------------------------------------------------------------
void Window::SetWindowMode(WindowMode mode)
{
    WindowMode previousMode = m_userSettings.m_windowMode;
    if (mode != previousMode)
    {
        m_userSettings.m_windowMode = mode;
        WindowModeChanged(previousMode);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Window::SetWindowedResolution(IntVec2 const& resolution)
{
    if (resolution == m_userSettings.m_windowedResolution)
    {
        return;
    }

    m_userSettings.m_windowedResolution = resolution;
    if (IsWindowed())
    {
        WindowModeChanged(WindowMode::Windowed); // Sizes the window for its mode, even if the mode is the same
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Window::SetIsMinimized(bool isMinimized)
{
    m_isMinimized = isMinimized;
}



//----------------------------------------------------------------------------------------------------------------------
bool Window::GetIsMinimized() const
{
    return m_isMinimized;
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 Window::GetActualWindowResolution() const
{
    return m_actualResolution;
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 Window::GetRenderResolution() const
{
    return GetActualWindowResolution() * m_userSettings.m_renderResolutionMultiplier;
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 Window::GetLastKnownWindowedPos() const
{
    return m_lastKnownWindowedPos;
}



//----------------------------------------------------------------------------------------------------------------------
void Window::SetHasFocus(bool hasFocus)
{
    m_hasFocus = hasFocus;

    WindowFocusChanged();
}



//----------------------------------------------------------------------------------------------------------------------
bool Window::HasFocus() const
{
    return m_hasFocus;
}



//----------------------------------------------------------------------------------------------------------------------
std::string Window::GetWindowTitle() const
{
    IntVec2 resolution = GetActualWindowResolution();
    IntVec2 renderResolution = GetRenderResolution();
    std::string focusString = m_hasFocus ? "Focused, " : "";
    std::string modeString = GetWindowModeName(m_userSettings.m_windowMode);
    std::string title = StringUtils::StringF("%s (%s%i/%i, %s)", m_config.m_windowTitle.c_str(), focusString.c_str(), resolution.x, resolution.y, modeString.c_str());
    return title;
}



//----------------------------------------------------------------------------------------------------------------------
void Window::RefreshWindowTitle()
{
    std::string windowTitle = GetWindowTitle();
    SetWindowTitle(windowTitle);
}



//----------------------------------------------------------------------------------------------------------------------
void Window::HandleWindowResolutionChanged(int width, int height)
{
    if (width == 0 || height == 0)
    {   
        // Invalid
        return;
    }

    if (m_isManuallyResizing)
    {
        m_userSettings.m_windowedResolution.x = width;
        m_userSettings.m_windowedResolution.y = height;
    }

    m_actualResolution = IntVec2(width, height);

    WindowSizeChanged();
}



//----------------------------------------------------------------------------------------------------------------------
void Window::ToggleUserManualResizing(bool isManuallyResizing)
{
    m_isManuallyResizing = isManuallyResizing;
}



//----------------------------------------------------------------------------------------------------------------------
RenderTargetID Window::GetRenderTarget() const
{
    return m_renderTargetID;
}



//----------------------------------------------------------------------------------------------------------------------
void Window::MarkFrameStalledByUser()
{
    s_wasFrameStalledByUser = true;
}



//----------------------------------------------------------------------------------------------------------------------
bool Window::ConsumeFrameStalledByUser()
{
    bool wasStalled = s_wasFrameStalledByUser;
    s_wasFrameStalledByUser = false;
    return wasStalled;
}



//----------------------------------------------------------------------------------------------------------------------
void Window::RegisterEvents()
{
    if (g_eventSystem && g_devConsole)
    {
        g_devConsole->AddDevConsoleCommandInfo("SetWindowMode", "mode", DevConsoleArgType::String);
        g_eventSystem->SubscribeMethod("SetWindowMode", this, &Window::HandleSetWindowMode);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Window::UnregisterEvents()
{
    if (g_eventSystem)
    {
        g_eventSystem->UnsubscribeMethod("SetWindowMode", this, &Window::HandleSetWindowMode);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Window::WindowSizeChanged()
{
    RefreshWindowTitle();

    if (m_renderTargetID != RendererUtils::InvalidID)
    {
        g_renderer->ResizeSwapChainRenderTarget(m_renderTargetID, GetRenderResolution());
    }

    NamedProperties args;
    args.Set("window", this);
    m_windowSizeChanged.Broadcast(args);
}



//----------------------------------------------------------------------------------------------------------------------
bool Window::HandleSetWindowMode(NamedProperties& args)
{
    WindowMode mode = GetWindowModeFromName(args.Get("mode", std::string()), WindowMode::Count);
    if (mode == WindowMode::Count)
    {
        DevConsoleUtils::LogWarning("Window mode is %s. Options: Windowed, Fullscreen, Borderless", GetWindowModeName(m_userSettings.m_windowMode));
        return false;
    }

    SetWindowMode(mode);
    DevConsoleUtils::LogSuccess("Window mode: %s", GetWindowModeName(mode));
    return false;
}