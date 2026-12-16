// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Window/Window.h"

#if defined(__EMSCRIPTEN__)

//----------------------------------------------------------------------------------------------------------------------
// EmscriptenWindow
//
// The browser canvas (#canvas) as a window. HTML5 input events are turned into the same window events Win32Window sends,
// with keys as Windows virtual key codes. The canvas always fills the page; window modes only matter for Fullscreen,
// which asks the browser to go fullscreen.
//
class EmscriptenWindow : public Window
{
public:

    EmscriptenWindow(WindowConfig const& config);

    virtual void BeginFrame() override;
    virtual void Shutdown() override;

    bool IsValid() const override;
    void SetWindowTitle(std::string const& newTitle) override;

    void Minimize() override;

    IntVec2 GetDesiredWindowResolution() const override;

    IntVec2 GetMouseClientPosition(bool originBottomLeft = true) const override;
    Vec2 GetMouseClientRelativePosition(bool originBottomLeft = true) const override;

    bool GiveFocus() override;

    void RefreshWindowSize() override;
    void HandleManualMove() override;

    // Browser event handling, called by the HTML5 callbacks
    void SetMouseCssPosition(double cssX, double cssY);
    Vec2 CssToRelativePosition(double cssX, double cssY) const;

private:

    void MakeWindow() override;
    void RegisterBrowserCallbacks();
    void UnregisterBrowserCallbacks();
    IntVec2 GetCanvasPixelSize() const;

    void WindowModeChanged(WindowMode previousMode) override;
    void WindowFocusChanged() override;

private:

    bool m_isMade = false;
    double m_mouseCssX = 0.0;
    double m_mouseCssY = 0.0;
};

#endif // __EMSCRIPTEN__
