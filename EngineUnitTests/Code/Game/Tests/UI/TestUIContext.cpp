// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/UI/UIContext.h"
#include "Engine/UI/UILayout.h"
#include "Engine/Window/Window.h"
#include <gtest/gtest.h>



//----------------------------------------------------------------------------------------------------------------------
// UI Context Tests
//
// Sends input through a fake window. There's no font, so no text, but nothing here depends on it.
//
namespace TestUIContext
{
    static AABB2 const s_leftBounds = AABB2(0.f, 0.f, 200.f, 100.f);
    static AABB2 const s_rightBounds = AABB2(300.f, 0.f, 500.f, 100.f);
    static Vec2 const s_onLeft = Vec2(100.f, 50.f);
    static Vec2 const s_onRight = Vec2(400.f, 50.f);
    static Vec2 const s_onNothing = Vec2(1000.f, 500.f);



    //----------------------------------------------------------------------------------------------------------------------
    static void ExpectNear(AABB2 const& box, AABB2 const& expected)
    {
        EXPECT_NEAR(box.mins.x, expected.mins.x, 0.01f);
        EXPECT_NEAR(box.mins.y, expected.mins.y, 0.01f);
        EXPECT_NEAR(box.maxs.x, expected.maxs.x, 0.01f);
        EXPECT_NEAR(box.maxs.y, expected.maxs.y, 0.01f);
    }



    //----------------------------------------------------------------------------------------------------------------------
    class FakeWindow : public Window
    {
    public:

        FakeWindow() : Window(WindowConfig())
        {
            m_hasFocus = true;
            m_actualResolution = IntVec2(1920, 1080);
        }

        void SetFakeResolution(IntVec2 const& resolution) { m_actualResolution = resolution; }
        void SetFakeMousePosition(Vec2 const& relativePosition) { m_relativeMousePosition = relativePosition; }

        bool IsValid() const override { return true; }
        void SetWindowTitle(std::string const&) override {}
        void Minimize() override {}
        IntVec2 GetDesiredWindowResolution() const override { return m_actualResolution; }
        IntVec2 GetMouseClientPosition(bool) const override { return IntVec2::ZeroVector; }
        Vec2 GetMouseClientRelativePosition(bool) const override { return m_relativeMousePosition; }
        bool GiveFocus() override { return true; }
        void RefreshWindowSize() override {}
        void HandleManualMove() override {}

    private:

        void MakeWindow() override {}
        void WindowModeChanged(WindowMode) override {}
        void WindowFocusChanged() override {}

        Vec2 m_relativeMousePosition = Vec2(0.f, 0.f);
    };



    //----------------------------------------------------------------------------------------------------------------------
    class UIContextTests : public ::testing::Test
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

        Vec2 GetRelativePosition(Vec2 const& uiPosition) const
        {
            return Vec2(uiPosition.x / 1920.f, uiPosition.y / 1080.f);
        }

        void Send(EventDelegate const& windowEvent, char const* codeName, int code, Vec2 const& uiPosition)
        {
            NamedProperties args;
            args.Set(Name(codeName), code);
            args.Set(Name("MousePosition"), GetRelativePosition(uiPosition));
            windowEvent.Broadcast(args);
        }

        void MouseDown(Vec2 const& uiPosition)
        {
            Send(m_window.m_mouseButtonDownEvent, "MouseButton", 0, uiPosition);
        }

        void MouseUp(Vec2 const& uiPosition)
        {
            Send(m_window.m_mouseButtonUpEvent, "MouseButton", 0, uiPosition);
        }

        void MoveMouse(Vec2 const& uiPosition)
        {
            m_window.SetFakeMousePosition(GetRelativePosition(uiPosition));
            m_input.Update(0.f);
        }

        // Each of these runs one frame with only that widget
        bool RunToggleFrame(bool& value)
        {
            m_ui.BeginFrame(m_input, m_window, nullptr);
            bool const didChange = m_ui.Toggle("Toggle", s_leftBounds, value);
            m_ui.EndFrame();
            m_input.EndFrame();
            return didChange;
        }

        bool RunSliderFrame(float& value)
        {
            m_ui.BeginFrame(m_input, m_window, nullptr);
            m_ui.m_style.m_sliderHandleWidth = 0.f; // So the ends of the slider are the ends of its bounds
            bool const didChange = m_ui.Slider("Slider", s_leftBounds, value, 0.f, 10.f);
            m_ui.EndFrame();
            m_input.EndFrame();
            return didChange;
        }

        bool RunSelectorFrame(int& selectedIndex)
        {
            m_ui.BeginFrame(m_input, m_window, nullptr);
            bool const didChange = m_ui.Selector("Selector", AABB2(0.f, 0.f, 500.f, 100.f), { "A", "B", "C" }, selectedIndex);
            m_ui.EndFrame();
            m_input.EndFrame();
            return didChange;
        }

        void KeyDown(int key)        {
            Send(m_window.m_keyDownEvent, "Key", key, s_onNothing);
        }

        // Two buttons side by side
        void RunFrame()
        {
            m_ui.BeginFrame(m_input, m_window, nullptr);
            m_ui.SetIsInteractive(m_isInteractive);
            m_wasLeftClicked = m_isLeftOnScreen && m_ui.Button("Left", s_leftBounds, "Left", m_leftParams);
            m_wasRightClicked = m_ui.Button("Right", s_rightBounds, "Right");
            m_ui.EndFrame();
            m_input.EndFrame();
        }

        FakeWindow m_window;
        InputSystem m_input = InputSystem(InputSystemConfig());
        Window* m_previousWindow = nullptr;

        UIContext m_ui;
        UIButtonParams m_leftParams;
        bool m_isInteractive = true;
        bool m_isLeftOnScreen = true;
        bool m_wasLeftClicked = false;
        bool m_wasRightClicked = false;
    };



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, ClickedOnPressClicksOnPressAndOnlyOnce)
    {
        m_leftParams.m_isClickedOnPress = true;

        MouseDown(s_onLeft);
        RunFrame();
        EXPECT_TRUE(m_wasLeftClicked);

        RunFrame(); // Still held
        EXPECT_FALSE(m_wasLeftClicked);

        MouseUp(s_onLeft);
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, ClicksOnReleaseAndOnlyOnce)
    {
        MouseDown(s_onLeft);
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);

        RunFrame(); // Still held

        MouseUp(s_onLeft);
        RunFrame();
        EXPECT_TRUE(m_wasLeftClicked);
        EXPECT_FALSE(m_wasRightClicked);

        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, PressAndReleaseMustBothBeOnTheButton)
    {
        MouseDown(s_onLeft);
        RunFrame();
        MouseUp(s_onRight);
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);
        EXPECT_FALSE(m_wasRightClicked);

        MouseDown(s_onNothing);
        RunFrame();
        MouseUp(s_onLeft);
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, ClicksDuringOneSlowFrameAllCount)
    {
        MouseDown(s_onLeft);
        MouseUp(s_onLeft);
        MouseDown(s_onRight);
        MouseUp(s_onRight);
        RunFrame();
        EXPECT_TRUE(m_wasLeftClicked);
        EXPECT_TRUE(m_wasRightClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, ReleasingOneAndPressingAnotherInTheSameFrame)
    {
        // Both ways around, since it shouldn't matter which button is added first
        MouseDown(s_onRight);
        RunFrame();
        MouseUp(s_onRight);
        MouseDown(s_onLeft);
        RunFrame();
        EXPECT_TRUE(m_wasRightClicked);
        EXPECT_FALSE(m_wasLeftClicked);

        MouseUp(s_onLeft);
        MouseDown(s_onRight);
        RunFrame();
        EXPECT_TRUE(m_wasLeftClicked);
        EXPECT_FALSE(m_wasRightClicked);

        MouseUp(s_onRight);
        RunFrame();
        EXPECT_TRUE(m_wasRightClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, ButtonThatDisappearsIsForgotten)
    {
        MouseDown(s_onLeft);
        RunFrame();

        m_isLeftOnScreen = false;
        RunFrame();

        m_isLeftOnScreen = true;
        MouseUp(s_onLeft);
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, LosingFocusDoesNotClick)
    {
        MouseDown(s_onLeft);
        RunFrame();

        m_window.SetHasFocus(false);
        MouseUp(s_onLeft); // The input system releases everything when focus is lost
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);

        m_window.SetHasFocus(true);
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, HotkeyClicks)
    {
        m_leftParams.m_hotkey = 'L';
        KeyDown('L');
        RunFrame();
        EXPECT_TRUE(m_wasLeftClicked);
        EXPECT_FALSE(m_wasRightClicked);

        RunFrame(); // Still held
        EXPECT_FALSE(m_wasLeftClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, DisabledButtonIgnoresInput)
    {
        m_leftParams.m_hotkey = 'L';
        m_leftParams.m_isEnabled = false;
        MouseDown(s_onLeft);
        MouseUp(s_onLeft);
        KeyDown('L');
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, NonInteractiveIgnoresInputButIsStillThere)
    {
        m_isInteractive = false;
        m_leftParams.m_hotkey = 'L';
        MouseDown(s_onLeft);
        MouseUp(s_onLeft);
        KeyDown('L');
        RunFrame();
        EXPECT_FALSE(m_wasLeftClicked);
        EXPECT_TRUE(m_ui.IsPointOverUI(GetRelativePosition(s_onLeft)));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, ToggleFlips)
    {
        bool value = false;
        MouseDown(s_onLeft);
        EXPECT_FALSE(RunToggleFrame(value));
        EXPECT_FALSE(value);

        MouseUp(s_onLeft);
        EXPECT_TRUE(RunToggleFrame(value));
        EXPECT_TRUE(value);

        // Twice in one slow frame is back where it started
        MouseDown(s_onLeft);
        MouseUp(s_onLeft);
        MouseDown(s_onLeft);
        MouseUp(s_onLeft);
        EXPECT_FALSE(RunToggleFrame(value));
        EXPECT_TRUE(value);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, SliderFollowsTheMouseUntilReleased)
    {
        float value = 2.f;
        MoveMouse(s_onLeft);
        EXPECT_FALSE(RunSliderFrame(value)); // Only hovering
        EXPECT_EQ(value, 2.f);

        MouseDown(s_onLeft);
        EXPECT_TRUE(RunSliderFrame(value));
        EXPECT_NEAR(value, 5.f, 0.01f);

        EXPECT_FALSE(RunSliderFrame(value)); // Held still

        MoveMouse(s_onNothing); // Past the end
        EXPECT_TRUE(RunSliderFrame(value));
        EXPECT_NEAR(value, 10.f, 0.01f);

        MouseUp(Vec2(50.f, 500.f)); // Not on it anymore, but still being dragged
        EXPECT_TRUE(RunSliderFrame(value));
        EXPECT_NEAR(value, 2.5f, 0.01f);

        MoveMouse(s_onLeft);
        EXPECT_FALSE(RunSliderFrame(value));
        EXPECT_NEAR(value, 2.5f, 0.01f);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, SliderIgnoresDragsFromElsewhere)
    {
        float value = 2.f;
        MouseDown(s_onNothing);
        RunSliderFrame(value);
        MoveMouse(s_onLeft);
        EXPECT_FALSE(RunSliderFrame(value));
        MouseUp(s_onLeft);
        EXPECT_FALSE(RunSliderFrame(value));
        EXPECT_EQ(value, 2.f);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, SelectorGoesAround)
    {
        Vec2 const onPrevious = Vec2(50.f, 50.f);
        Vec2 const onNext = Vec2(450.f, 50.f);

        int selectedIndex = 0;
        MouseDown(onPrevious);
        MouseUp(onPrevious);
        EXPECT_TRUE(RunSelectorFrame(selectedIndex));
        EXPECT_EQ(selectedIndex, 2);

        MouseDown(onNext);
        MouseUp(onNext);
        EXPECT_TRUE(RunSelectorFrame(selectedIndex));
        EXPECT_EQ(selectedIndex, 0);

        MouseDown(onNext);
        MouseUp(onNext);
        MouseDown(onNext);
        MouseUp(onNext);
        EXPECT_TRUE(RunSelectorFrame(selectedIndex));
        EXPECT_EQ(selectedIndex, 2);

        EXPECT_FALSE(RunSelectorFrame(selectedIndex));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, ProgressBarStaysInsideItsBounds)
    {
        m_ui.BeginFrame(m_input, m_window, nullptr);
        m_ui.ProgressBar(s_leftBounds, 0.5f, "");
        m_ui.ProgressBar(s_leftBounds, 2.f, "");
        m_ui.ProgressBar(s_leftBounds, -1.f, "");
        m_ui.EndFrame();

        // The background, then the fill
        std::vector<UIDrawCommand> const& commands = m_ui.GetDrawList().GetCommands();
        ASSERT_EQ(commands.size(), 6u);
        EXPECT_NEAR(commands[1].m_bounds.GetWidth(), s_leftBounds.GetWidth() * 0.5f, 0.01f);
        EXPECT_NEAR(commands[3].m_bounds.GetWidth(), s_leftBounds.GetWidth(), 0.01f);
        EXPECT_NEAR(commands[5].m_bounds.GetWidth(), 0.f, 0.01f);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // In a default font every letter is a square, so as wide as the text size
    //
    TEST_F(UIContextTests, TooltipShowsNextToWhatTheMouseIsOn)
    {
        Font const font;
        AABB2 const onTheRight = AABB2(1700.f, 1000.f, 1920.f, 1080.f);

        MoveMouse(s_onNothing);
        m_ui.BeginFrame(m_input, m_window, &font);
        m_ui.Tooltip(s_leftBounds, "Text");
        EXPECT_TRUE(m_ui.GetDrawList().GetCommands().empty());
        m_ui.EndFrame();

        MoveMouse(s_onLeft);
        m_ui.BeginFrame(m_input, m_window, &font);
        m_ui.Tooltip(s_leftBounds, "Text");
        ASSERT_FALSE(m_ui.GetDrawList().GetCommands().empty());
        EXPECT_GT(m_ui.GetDrawList().GetCommands()[0].m_bounds.mins.x, s_leftBounds.maxs.x);
        EXPECT_GE(m_ui.GetDrawList().GetCommands()[0].m_bounds.mins.y, 0.f);
        m_ui.EndFrame();

        // No room on the right
        MoveMouse(onTheRight.GetCenter());
        m_ui.BeginFrame(m_input, m_window, &font);
        m_ui.Tooltip(onTheRight, "Text");
        ASSERT_FALSE(m_ui.GetDrawList().GetCommands().empty());
        EXPECT_LT(m_ui.GetDrawList().GetCommands()[0].m_bounds.maxs.x, onTheRight.mins.x);
        m_ui.EndFrame();
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(FontTests, WrapText)
    {
        Font const font;
        EXPECT_EQ(font.WrapText(1.f, 7.f, "one two three"), "one two\nthree");
        EXPECT_EQ(font.WrapText(1.f, 3.f, "one two three"), "one\ntwo\nthree");
        EXPECT_EQ(font.WrapText(1.f, 7.f, "one\ntwo six"), "one\ntwo six"); // Keeps the line breaks it already has
        EXPECT_EQ(font.WrapText(1.f, 2.f, "long"), "long");
        EXPECT_EQ(font.WrapText(1.f, 5.f, ""), "");
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, IsPointOverUI)    {
        RunFrame();
        EXPECT_TRUE(m_ui.IsPointOverUI(GetRelativePosition(s_onLeft)));
        EXPECT_TRUE(m_ui.IsPointOverUI(GetRelativePosition(s_onRight)));
        EXPECT_FALSE(m_ui.IsPointOverUI(GetRelativePosition(s_onNothing)));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(UIContextTests, ScreenSizeInUnits)
    {
        RunFrame();
        ExpectNear(m_ui.GetBounds(), AABB2(0.f, 0.f, 1920.f, 1080.f));

        m_window.SetFakeResolution(IntVec2(3840, 2160));
        RunFrame();
        ExpectNear(m_ui.GetBounds(), AABB2(0.f, 0.f, 1920.f, 1080.f));

        m_window.SetFakeResolution(IntVec2(500, 500)); // Narrow
        RunFrame();
        ExpectNear(m_ui.GetBounds(), AABB2(0.f, 0.f, 1440.f, 1440.f));

        m_window.SetFakeResolution(IntVec2::ZeroVector); // Keeps the last one
        RunFrame();
        ExpectNear(m_ui.GetBounds(), AABB2(0.f, 0.f, 1440.f, 1440.f));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(UIIDTests, NamesAndIndicesAreDifferent)
    {
        EXPECT_FALSE(UIID().IsValid());
        EXPECT_TRUE(UIID("Card").IsValid());
        EXPECT_TRUE(UIID("Card", 1) == UIID("Card", 1));
        EXPECT_TRUE(UIID("Card", 1) != UIID("Card", 2));
        EXPECT_TRUE(UIID("Card") != UIID("Tower"));
        EXPECT_TRUE(UIID("Card").GetChild(0) != UIID("Card"));
        EXPECT_TRUE(UIID("Card").GetChild(0) != UIID("Card").GetChild(1));
        EXPECT_TRUE(UIID("Card").GetChild(0) != UIID("Tower").GetChild(0));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(UILayoutTests, CutsShrinkTheBox)
    {
        AABB2 box = AABB2(0.f, 0.f, 100.f, 100.f);

        ExpectNear(UILayout::CutTop(box, 20.f, 5.f), AABB2(0.f, 80.f, 100.f, 100.f));
        ExpectNear(box, AABB2(0.f, 0.f, 100.f, 75.f));

        ExpectNear(UILayout::CutBottom(box, 10.f, 5.f), AABB2(0.f, 0.f, 100.f, 10.f));
        ExpectNear(box, AABB2(0.f, 15.f, 100.f, 75.f));

        ExpectNear(UILayout::CutLeft(box, 30.f), AABB2(0.f, 15.f, 30.f, 75.f));
        ExpectNear(box, AABB2(30.f, 15.f, 100.f, 75.f));

        ExpectNear(UILayout::CutRight(box, 500.f, 5.f), AABB2(30.f, 15.f, 100.f, 75.f)); // More than there is
        EXPECT_NEAR(box.GetWidth(), 0.f, 0.01f);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(UILayoutTests, AnchorAndColumns)
    {
        AABB2 container = AABB2(0.f, 0.f, 100.f, 100.f);
        ExpectNear(UILayout::Anchor(container, Vec2(20.f, 10.f), Vec2(-1.f, 1.f), 5.f), AABB2(5.f, 85.f, 25.f, 95.f));
        ExpectNear(UILayout::Anchor(container, Vec2(20.f, 10.f), Vec2(0.f, 0.f), 5.f), AABB2(40.f, 45.f, 60.f, 55.f));
        ExpectNear(UILayout::GetColumn(container, 0, 3, 5.f), AABB2(0.f, 0.f, 30.f, 100.f));
        ExpectNear(UILayout::GetColumn(container, 2, 3, 5.f), AABB2(70.f, 0.f, 100.f, 100.f));
    }
}
