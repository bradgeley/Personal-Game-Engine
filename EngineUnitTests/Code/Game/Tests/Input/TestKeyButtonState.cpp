// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Input/KeyButtonState.h"
#include <gtest/gtest.h>



//----------------------------------------------------------------------------------------------------------------------
// Key Button State Tests
//
namespace TestKeyButtonState
{
    //----------------------------------------------------------------------------------------------------------------------
    TEST(KeyButtonState, TapWithinOneFrameIsPressedAndReleased)
    {
        KeyButtonState key;
        key.Press();
        key.Release();

        EXPECT_TRUE(key.WasJustPressed());
        EXPECT_TRUE(key.WasJustReleased());
        EXPECT_FALSE(key.IsPressed());

        key.OnNextFrame();
        EXPECT_FALSE(key.WasJustPressed());
        EXPECT_FALSE(key.WasJustReleased());
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(KeyButtonState, ReleasedAndPressedAgainWithinOneFrame)
    {
        KeyButtonState key;
        key.Press();
        key.OnNextFrame();

        key.Release();
        key.Press();

        EXPECT_TRUE(key.WasJustPressed());
        EXPECT_TRUE(key.WasJustReleased());
        EXPECT_TRUE(key.IsPressed());
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(KeyButtonState, HoldingIsOnlyJustPressedOnce)
    {
        KeyButtonState key;
        key.Press();
        EXPECT_TRUE(key.WasJustPressed());
        key.OnNextFrame();

        key.Press(); // Windows sends repeats while a key is held
        EXPECT_FALSE(key.WasJustPressed());
        EXPECT_TRUE(key.IsPressed());
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(KeyButtonState, ReleaseWhileUpDoesNothing)
    {
        KeyButtonState key;
        key.Release();
        EXPECT_FALSE(key.WasJustReleased());
    }
}
