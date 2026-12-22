// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Window/Window.h"
#include <gtest/gtest.h>



//----------------------------------------------------------------------------------------------------------------------
// Input System Tests
//
// Sends input through a fake window, the way the real window does when it reads its messages at the start of a frame.
//
namespace TestInputSystem
{
    //----------------------------------------------------------------------------------------------------------------------
    class FakeWindow : public Window
    {
    public:

        FakeWindow() : Window(WindowConfig()) {}

        bool IsValid() const override { return true; }
        void SetWindowTitle(std::string const&) override {}
        void Minimize() override {}
        IntVec2 GetDesiredWindowResolution() const override { return IntVec2(100, 100); }
        IntVec2 GetMouseClientPosition(bool) const override { return IntVec2::ZeroVector; }
        Vec2 GetMouseClientRelativePosition(bool) const override { return Vec2::ZeroVector; }
        bool GiveFocus() override { return true; }
        void RefreshWindowSize() override {}
        void HandleManualMove() override {}

    private:

        void MakeWindow() override {}
        void WindowModeChanged(WindowMode) override {}
        void WindowFocusChanged() override {}
    };



    //----------------------------------------------------------------------------------------------------------------------
    class InputSystemTests : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            m_previousWindow = g_window;
            g_window = &m_window;
            m_input.Startup();
        }

        void TearDown() override
        {
            m_input.Shutdown();
            g_window = m_previousWindow;
        }

        void Send(EventDelegate const& windowEvent, char const* codeName, int code, Vec2 const& mousePosition)
        {
            NamedProperties args;
            args.Set(Name(codeName), code);
            args.Set(Name("MousePosition"), mousePosition);
            windowEvent.Broadcast(args);
        }

        void KeyDown(int key, Vec2 const& mousePosition = Vec2::ZeroVector)
        {
            Send(m_window.m_keyDownEvent, "Key", key, mousePosition);
        }

        void KeyUp(int key, Vec2 const& mousePosition = Vec2::ZeroVector)
        {
            Send(m_window.m_keyUpEvent, "Key", key, mousePosition);
        }

        void Click(Vec2 const& mousePosition)
        {
            Send(m_window.m_mouseButtonDownEvent, "MouseButton", 0, mousePosition);
            Send(m_window.m_mouseButtonUpEvent, "MouseButton", 0, mousePosition);
        }

        FakeWindow m_window;
        InputSystem m_input = InputSystem(InputSystemConfig());
        Window* m_previousWindow = nullptr;
    };



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(InputSystemTests, TapWithinOneFrameIsNotLost)
    {
        KeyDown('H');
        KeyUp('H');

        EXPECT_TRUE(m_input.WasKeyJustPressed('H'));
        EXPECT_TRUE(m_input.WasKeyJustReleased('H'));
        EXPECT_FALSE(m_input.IsKeyDown('H'));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(InputSystemTests, EventsKeepTheirOrderAndMousePosition)
    {
        // Two towers placed in one slow frame
        KeyDown('1');
        KeyUp('1');
        Click(Vec2(0.25f, 0.5f));
        KeyDown('2');
        KeyUp('2');
        Click(Vec2(0.75f, 0.5f));

        std::vector<InputEvent> const& events = m_input.GetFrameEvents();
        ASSERT_EQ(events.size(), 8);
        EXPECT_TRUE(events[0].WasKeyJustPressed('1'));
        EXPECT_TRUE(events[1].WasKeyJustReleased('1'));
        EXPECT_TRUE(events[2].WasMouseButtonJustPressed(0));
        EXPECT_EQ(events[2].GetMouseClientRelativePosition(), Vec2(0.25f, 0.5f));
        EXPECT_TRUE(events[3].WasMouseButtonJustReleased(0));
        EXPECT_TRUE(events[4].WasKeyJustPressed('2'));
        EXPECT_TRUE(events[6].WasMouseButtonJustPressed(0));
        EXPECT_EQ(events[6].GetMouseClientRelativePosition(), Vec2(0.75f, 0.5f));

        // A key and a mouse button with the same number aren't confused
        EXPECT_FALSE(events[2].WasKeyJustPressed(0));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(InputSystemTests, EventsRememberWhatWasHeld)
    {
        KeyDown((int) KeyCode::Shift);
        Click(Vec2::ZeroVector);
        KeyUp((int) KeyCode::Shift);
        Click(Vec2::ZeroVector);

        std::vector<InputEvent> const& events = m_input.GetFrameEvents();
        ASSERT_EQ(events.size(), 6);
        EXPECT_TRUE(events[1].IsKeyDown(KeyCode::Shift));
        EXPECT_TRUE(events[1].IsMouseButtonDown(0));
        EXPECT_FALSE(events[2].IsMouseButtonDown(0));
        EXPECT_FALSE(events[4].IsKeyDown(KeyCode::Shift));
        EXPECT_FALSE(m_input.IsKeyDown(KeyCode::Shift));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(InputSystemTests, HoldingAKeyOnlyAddsOneEvent)
    {
        KeyDown('A');
        KeyDown('A');
        KeyDown('A');
        EXPECT_EQ(m_input.GetFrameEvents().size(), 1);

        m_input.EndFrame();
        KeyDown('A');
        EXPECT_TRUE(m_input.GetFrameEvents().empty());
        EXPECT_FALSE(m_input.WasKeyJustPressed('A'));
        EXPECT_TRUE(m_input.IsKeyDown('A'));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(InputSystemTests, EventsOnlyLastOneFrame)
    {
        KeyDown('A');
        KeyUp('A');
        m_input.EndFrame();

        EXPECT_TRUE(m_input.GetFrameEvents().empty());
        EXPECT_FALSE(m_input.WasKeyJustPressed('A'));
        EXPECT_FALSE(m_input.WasKeyJustReleased('A'));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(InputSystemTests, LosingFocusReleasesHeldKeys)
    {
        KeyDown('A');
        m_input.EndFrame();

        NamedProperties args;
        args.Set(Name("HasFocus"), false);
        m_window.m_focusChanged.Broadcast(args);

        ASSERT_EQ(m_input.GetFrameEvents().size(), 1);
        EXPECT_TRUE(m_input.GetFrameEvents()[0].WasKeyJustReleased('A'));
        EXPECT_FALSE(m_input.IsKeyDown('A'));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(InputUtilsTests, KeyNamesFindTheirOwnKey)
    {
        for (int key = 1; key < MAX_INPUT_KEYS; ++key)
        {
            std::string const name = InputUtils::GetKeyName(key);
            if (!name.empty())
            {
                EXPECT_EQ(InputUtils::GetKeyFromName(name), key) << name;
                EXPECT_FALSE(InputUtils::IsModifierKey(key)) << name;
            }
        }
        EXPECT_EQ(InputUtils::GetKeyName('W'), "W");
        EXPECT_EQ(InputUtils::GetKeyFromName(""), 0);
        EXPECT_EQ(InputUtils::GetKeyFromName("Not a key"), 0);
        EXPECT_TRUE(InputUtils::IsModifierKey(static_cast<int>(KeyCode::Shift)));
        EXPECT_TRUE(InputUtils::IsModifierKey(static_cast<int>(KeyCode::Ctrl)));
    }
}
