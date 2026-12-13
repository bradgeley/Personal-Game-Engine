// Bradley Christensen 2022-2025
#include "pch.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Time/Timer.h"
#include "Engine/Time/Clock.h"
#include <gtest/gtest.h>
#include <thread>
#include <chrono>



//----------------------------------------------------------------------------------------------------------------------
// Timer Unit Tests
//
namespace TestTimer
{
    //-----------------------------------------------------------------------------------------------------------------------
    static void WaitMilliseconds(int ms)
    {
        auto start = std::chrono::high_resolution_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::high_resolution_clock::now() - start).count() < ms) {}
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test 1: Constructor and Set
    //
    TEST(TimerTests, ConstructorAndSet)
    {
        Clock clock;
        Timer t1(&clock);
        EXPECT_EQ(t1.m_parentClock, &clock);
        EXPECT_EQ(t1.m_durationSeconds, 0.0);
        EXPECT_EQ(t1.m_remainingSeconds, 0.0);
        EXPECT_FALSE(t1.m_looping);

        Timer t2(&clock, 2.5, true);
        EXPECT_EQ(t2.m_parentClock, &clock);
        EXPECT_EQ(t2.m_durationSeconds, 2.5);
        EXPECT_EQ(t2.m_remainingSeconds, 2.5);
        EXPECT_TRUE(t2.m_looping);

        bool setResult = t1.Set(&clock, 1.5, false);
        EXPECT_TRUE(setResult);
        EXPECT_EQ(t1.m_parentClock, &clock);
        EXPECT_EQ(t1.m_durationSeconds, 1.5);
        EXPECT_EQ(t1.m_remainingSeconds, 1.5);
        EXPECT_FALSE(t1.m_looping);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test 2: Getters
    //
    TEST(TimerTests, Getters)
    {
        Clock clock;
        Timer timer(&clock, 3.0, false);

        EXPECT_EQ(timer.GetParentClock(), &clock);
        EXPECT_DOUBLE_EQ(timer.GetDurationSeconds(), 3.0);
        EXPECT_DOUBLE_EQ(timer.GetRemainingSeconds(), 3.0);
        EXPECT_DOUBLE_EQ(timer.GetRemainingFraction(), 1.0);
        EXPECT_DOUBLE_EQ(timer.GetElapsedFraction(), 0.0);
        EXPECT_FALSE(timer.IsComplete());
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test 3: Timer with Nested Clocks and Time Dilation
    //
    TEST(TimerTests, UpdateAndCompletion)
    {
        Clock clock;
        Timer timer(&clock, 0.1, false);

        // Timer should not be complete initially
        EXPECT_FALSE(timer.IsComplete());

        // Simulate time passing
        bool completedOnce = false;
        for (int i = 0; i < 10; ++i)
        {
			WaitMilliseconds(15);

            clock.Update();
            bool complete = timer.Update();
            if (complete) 
            {
                EXPECT_FALSE(completedOnce);
                completedOnce = complete;
            }
        }

        EXPECT_TRUE(timer.IsComplete());
        EXPECT_TRUE(completedOnce);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test 4: GetRemainingFraction and GetElapsedFraction
    //
    TEST(TimerTests, Fractions)
    {
        Clock clock;
        Timer timer(&clock, 0.1, false);

        clock.Update();
        timer.Update();
        double beforeRemaining = timer.GetRemainingFraction();
        double beforeElapsed = timer.GetElapsedFraction();

        WaitMilliseconds(75);

        clock.Update();
        timer.Update();
        double afterRemaining = timer.GetRemainingFraction();
        double afterElapsed = timer.GetElapsedFraction();

        EXPECT_LT(afterRemaining, beforeRemaining);
        EXPECT_GT(timer.GetElapsedFraction(), 0.0);
        EXPECT_LE(timer.GetElapsedFraction(), 1.0);
        EXPECT_NEAR(beforeRemaining, 1.0, 0.01);
        EXPECT_NEAR(afterRemaining, 0.25, 0.01);

        EXPECT_NEAR(beforeElapsed, 0.0, 0.01);
        EXPECT_NEAR(afterElapsed, 0.75, 0.01);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test 5: Timer with Nested Clocks and Time Dilation
    //
    TEST(TimerTests, TimerWithNestedClocksAndTimeDilation)
    {
        // Create parent and child clocks
        Clock parentClock;
        Clock childClock(&parentClock);

        // Set time dilations < 1
        parentClock.SetLocalTimeDilation(0.5);   // Parent runs at half speed
        childClock.SetLocalTimeDilation(0.5);    // Child runs at half speed of parent (total 0.25)

        // Timer on child clock, 0.01s duration (real time should be 0.04s due to dilation)
        Timer timer(&childClock, 0.01, false);

        // Simulate time passing on parent clock
        double elapsedRealTime = 0.0;
        bool completed = false;
        while (!completed && elapsedRealTime < 2.0) // safety cap
        {
            WaitMilliseconds(1);
            elapsedRealTime += 0.001;

            parentClock.Update(); // Only update parent; child gets updated via parent
            completed = timer.Update();
        }

        // Timer should be complete, and real time should be close to 0.04s (0.01 / 0.25)
        EXPECT_TRUE(timer.IsComplete());
        EXPECT_NEAR(elapsedRealTime, 0.04, 0.01);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // A non-looping timer updated with explicit deltas reports completion once, not every update after
    //
    TEST(TimerTests, NonLoopingUpdateDeltaCompletesOnce)
    {
        Timer timer(1.0, false);
        EXPECT_FALSE(timer.Update(0.6));
        EXPECT_TRUE(timer.Update(0.6));
        EXPECT_FALSE(timer.Update(0.6));
        EXPECT_FALSE(timer.Update(0.6));
        EXPECT_TRUE(timer.IsComplete());
        EXPECT_DOUBLE_EQ(timer.GetRemainingSeconds(), 0.0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(TimerTests, NonLoopingUpdateAndCountCountsOnce)
    {
        Timer timer(1.0, false);
        EXPECT_EQ(timer.UpdateAndCount(5.0), 1);
        EXPECT_EQ(timer.UpdateAndCount(5.0), 0);
        EXPECT_EQ(timer.UpdateAndCount(5.0), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(TimerTests, LoopingUpdateAndCountCountsMultipleLoops)
    {
        Timer timer(1.0, true);
        EXPECT_EQ(timer.UpdateAndCount(0.5), 0);
        EXPECT_EQ(timer.UpdateAndCount(2.75), 3); // 0.5 remaining, overshoot by 2.25 -> 3 loops, 0.75 remaining
        EXPECT_NEAR(timer.GetRemainingSeconds(), 0.75, 1e-9);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Zero duration looping timer used to divide by zero, cast inf to int, and die on the assert
    //
    TEST(TimerTests, LoopingUpdateAndCountZeroDuration)
    {
        Timer timer(0.0, true);
        EXPECT_EQ(timer.UpdateAndCount(0.016), 1);
        EXPECT_EQ(timer.UpdateAndCount(0.016), 1);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Overshooting by exactly k durations can make the division round just under k, leaving 0 remaining. That used to
    // trip the assert (and kill the process); the timer must always end with remaining time > 0.
    //
    TEST(TimerTests, LoopingUpdateAndCountExactMultiplesStayPositive)
    {
        double durations[] = { 0.1, 0.2, 0.3, 0.7, 1.0 / 3.0, 1.0 / 60.0, 1.0 / 7.0, 0.05, 1.1, 2.3 };
        for (double duration : durations)
        {
            for (int k = 1; k <= 500; ++k)
            {
                Timer timer(duration, true);
                timer.ForceComplete();
                double delta = k * duration;
                int count = timer.UpdateAndCount(delta);
                ASSERT_GT(timer.GetRemainingSeconds(), 0.0) << "duration " << duration << " k " << k;
                EXPECT_TRUE(count == k || count == k + 1) << "duration " << duration << " k " << k << " count " << count;
            }
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    // ForceComplete on a looping timer (used to make the first loop fire immediately) must not stop the clock-based
    // Update from ever firing again
    //
    TEST(TimerTests, LoopingForceCompleteThenClockUpdate)
    {
        Clock clock;
        Timer timer(&clock, 1.0, true);
        timer.ForceComplete();

        clock.Update(0.1);
        EXPECT_TRUE(timer.Update());
        EXPECT_NEAR(timer.GetRemainingSeconds(), 0.9, 1e-9);

        int numFired = 0;
        for (int i = 0; i < 10; ++i)
        {
            clock.Update(0.1);
            numFired += timer.Update() ? 1 : 0;
        }
        EXPECT_EQ(numFired, 1);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(TimerTests, SerializeKeepsRemainingTime)
    {
        Timer original(2.0, true);
        original.Update(0.5);

        BinaryArchive writer;
        writer.Serialize(original);

        Timer loaded;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(loaded);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();

        EXPECT_FALSE(loaded.Update(1.0));
        EXPECT_TRUE(loaded.Update(0.6));
        EXPECT_TRUE(loaded.m_looping);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(TimerTests, SerializeReplacesEverythingInTheLoadedTimer)
    {
        Timer original(3.0, false);
        original.Update(1.0);
        BinaryArchive writer;
        writer.Serialize(original);

        Timer loaded(10.0, true);
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(loaded);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();
        EXPECT_EQ(loaded.GetDurationSeconds(), 3.0);
        EXPECT_EQ(loaded.GetRemainingSeconds(), 2.0);
        EXPECT_FALSE(loaded.m_looping);
        EXPECT_EQ(loaded.GetParentClock(), nullptr);
    }



    //------------------------------------------------------------------------------------------------------------------
    // A finished timer must not go off a second time just because it was loaded
    //
    TEST(TimerTests, SerializedCompleteTimerStaysComplete)
    {
        Timer original(1.0);
        EXPECT_TRUE(original.Update(2.0));
        BinaryArchive writer;
        writer.Serialize(original);

        Timer loaded;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(loaded);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();
        EXPECT_TRUE(loaded.IsComplete());
        EXPECT_FALSE(loaded.Update(1.0));
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(TimerTests, SerializedLoopingTimerFiresAtTheSameTimes)
    {
        Timer original(0.3, true);
        original.UpdateAndCount(1.0);
        BinaryArchive writer;
        writer.Serialize(original);

        Timer loaded;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(loaded);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();

        for (int i = 0; i < 100; ++i)
        {
            ASSERT_EQ(loaded.UpdateAndCount(0.13), original.UpdateAndCount(0.13)) << "Update " << i;
            ASSERT_EQ(loaded.GetRemainingSeconds(), original.GetRemainingSeconds()) << "Update " << i;
        }
    }
}
