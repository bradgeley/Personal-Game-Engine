// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Time/FrameLimiter.h"
#include "Engine/Time/Time.h"
#include <gtest/gtest.h>



//----------------------------------------------------------------------------------------------------------------------
// Frame Limiter Tests
//
// Only checks for waiting too little. Waiting too long depends on how busy the machine is.
//
namespace TestFrameLimiter
{
    //----------------------------------------------------------------------------------------------------------------------
    static void BusyWaitSeconds(double seconds)
    {
        double endTime = Time::GetCurrentTimeSeconds() + seconds;
        while (Time::GetCurrentTimeSeconds() < endTime) {}
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(FrameLimiter, CapsFrameRate)
    {
        FrameLimiter limiter;
        BusyWaitSeconds(0.02);
        limiter.WaitForNextFrame(100); // Late, so starts from here

        double startTime = Time::GetCurrentTimeSeconds();
        for (int i = 0; i < 20; ++i)
        {
            limiter.WaitForNextFrame(100);
        }
        EXPECT_GE(Time::GetCurrentTimeSeconds() - startTime, 0.198);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(FrameLimiter, DoesNotCatchUpAfterSlowFrame)
    {
        FrameLimiter limiter;
        BusyWaitSeconds(0.02);
        limiter.WaitForNextFrame(100);

        BusyWaitSeconds(0.05); // Five frames late
        limiter.WaitForNextFrame(100);

        double startTime = Time::GetCurrentTimeSeconds();
        limiter.WaitForNextFrame(100);
        EXPECT_GE(Time::GetCurrentTimeSeconds() - startTime, 0.009);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(FrameLimiter, ZeroMeansNoCap)
    {
        FrameLimiter limiter;
        double startTime = Time::GetCurrentTimeSeconds();
        for (int i = 0; i < 1000; ++i)
        {
            limiter.WaitForNextFrame(0);
        }
        EXPECT_LT(Time::GetCurrentTimeSeconds() - startTime, 0.5);
    }
}
