// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Window/Window.h"

#if defined(_WIN32)

//----------------------------------------------------------------------------------------------------------------------
// Win32Window
//
// A Windows window, used for rendering stuff.
//
class Win32Window : public Window
{
public:

    Win32Window(WindowConfig const& config);
    
    virtual void BeginFrame() override;
    virtual void Shutdown() override;

    bool IsValid() const;
    void SetWindowTitle(std::string const& newTitle);

    void* GetHWND() const;

    void Minimize();

    IntVec2 GetDesiredWindowResolution() const;

    IntVec2 GetMouseClientPosition(bool originBottomLeft = true) const;
    Vec2 GetMouseClientRelativePosition(bool originBottomLeft = true) const;

    Vec2 GetMessageMouseClientRelativePosition() const; // Where the mouse was when the message being handled was sent

    bool GiveFocus();

    void RefreshWindowSize();
    void HandleManualMove();

    // Win32 Specific Functions
    uint32_t GetWindowStyleFlags() const;
    uint32_t GetWindowStyleExFlags() const;
    void MakeChildOf(Window* parentWindow);

private:

    void MakeWindow();
    void RunMessagePump();
    IntVec2 ScreenToClientPosition(IntVec2 const& screenPosition, bool originBottomLeft) const;
    Vec2 GetRelativeClientPosition(IntVec2 const& clientPosition) const;

    void WindowModeChanged(WindowMode previousMode);
    void WindowFocusChanged();
};

#endif // _WIN32