// Bradley Christensen 2022-2025
#include "pch.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Events/EventUtils.h"
#include "Engine/Events/EventDelegate.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/NameTable.h"
#include <gtest/gtest.h>



//-----------------------------------------------------------------------------------------------------------------------
void StartupTest()
{
    g_eventSystem = new EventSystem(EventSystemConfig{});
    g_eventSystem->Startup();
}



//-----------------------------------------------------------------------------------------------------------------------
void ShutdownTest()
{
    if (g_eventSystem)
    {
        g_eventSystem->Shutdown();
        delete g_eventSystem;
        g_eventSystem = nullptr;
    }
}



//-----------------------------------------------------------------------------------------------------------------------
bool TestFunc1(NamedProperties& args)
{
    int* counter = nullptr;
    counter = args.Get<int*>("counter", counter);
    if (counter)
    {
        (*counter)++;
    }
    return false; // Only return true if you want to consume the event
}



//-----------------------------------------------------------------------------------------------------------------------
// Counts TestFunc1b calls. Its only job is to make TestFunc1b's body differ from TestFunc1's: Release links with
// identical COMDAT folding (/OPT:ICF), which would merge two identical functions into one address, and then
// subscribing both is a double binding (a fatal error)
static int s_testFunc1bCalls = 0;



//-----------------------------------------------------------------------------------------------------------------------
bool TestFunc1b(NamedProperties& args) // Same as TestFunc1, but a different function (binding one function twice is a fatal error)
{
    ++s_testFunc1bCalls;
    int* counter = nullptr;
    counter = args.Get<int*>("counter", counter);
    if (counter)
    {
        (*counter)++;
    }
    return false;
}



//-----------------------------------------------------------------------------------------------------------------------
bool TestFunc2(NamedProperties& args)
{
    int* counter = nullptr;
    counter = args.Get<int*>("counter", counter);
    if (counter)
    {
        (*counter)++;
    }
    return true; // Consumes the event, stops further propagation
}



//-----------------------------------------------------------------------------------------------------------------------
struct TestObj
{
    int callCount = 0;
    bool shouldReturn = false; // Default to not consuming

    bool OnEvent(NamedProperties&)
    {
        ++callCount;
        return shouldReturn;
    }
};



//-----------------------------------------------------------------------------------------------------------------------
// Event System Tests
//
namespace EventSystemTests
{

    //-----------------------------------------------------------------------------------------------------------------------
    // Test that global events work with multiple subscribers
    //
    TEST(EventSystemTests, MultipleSubscribers)
    {
        StartupTest();

        int counter = 0;
        NamedProperties args;
        args.Set("counter", &counter);

        // Two different functions: subscribing the same function twice is a deliberate fatal error (double binding)
        EventUtils::SubscribeEventCallbackFunction("TestEvent", TestFunc1);
        EventUtils::SubscribeEventCallbackFunction("TestEvent", TestFunc1b);

        int numCalled = EventUtils::FireEvent("TestEvent", args);

        EXPECT_EQ(counter, 2);
        EXPECT_EQ(numCalled, 2);

        ShutdownTest();
    }



    //-----------------------------------------------------------------------------------------------------------------------
    // Unsubscribing a function must only remove that function, even when methods are bound to the same event
    //
    TEST(EventSystemTests, UnsubscribeFunction_WithMethodOnSameEvent)
    {
        StartupTest();

        int counter = 0;
        NamedProperties args;
        args.Set("counter", &counter);

        TestObj obj;
        g_eventSystem->SubscribeMethod("TestEvent", &obj, &TestObj::OnEvent);
        g_eventSystem->SubscribeFunction("TestEvent", TestFunc1);
        EXPECT_TRUE(g_eventSystem->IsFunctionBound("TestEvent", TestFunc1));
        EXPECT_FALSE(g_eventSystem->IsFunctionBound("TestEvent", TestFunc2));

        g_eventSystem->UnsubscribeFunction("TestEvent", TestFunc1);
        EXPECT_FALSE(g_eventSystem->IsFunctionBound("TestEvent", TestFunc1));
        EXPECT_TRUE(g_eventSystem->IsMethodBound("TestEvent", &obj, &TestObj::OnEvent));

        int numCalled = g_eventSystem->FireEvent("TestEvent", args);
        EXPECT_EQ(numCalled, 1);
        EXPECT_EQ(counter, 0);
        EXPECT_EQ(obj.callCount, 1);

        g_eventSystem->UnsubscribeMethod("TestEvent", &obj, &TestObj::OnEvent);
        EXPECT_FALSE(g_eventSystem->IsEventBound("TestEvent"));

        ShutdownTest();
    }



    //-----------------------------------------------------------------------------------------------------------------------
    // EventDelegate must be able to find and remove function subscribers (it used to never match them)
    //
    TEST(EventSystemTests, EventDelegate_UnsubscribeFunction)
    {
        int counter = 0;
        NamedProperties args;
        args.Set("counter", &counter);

        TestObj obj;
        EventDelegate delegateObj;
        delegateObj.SubscribeFunction(TestFunc1);
        delegateObj.SubscribeMethod(&obj, &TestObj::OnEvent);

        EXPECT_TRUE(delegateObj.IsFunctionBound(TestFunc1));
        EXPECT_FALSE(delegateObj.IsFunctionBound(TestFunc2));

        delegateObj.UnsubscribeFunction(TestFunc1);
        EXPECT_FALSE(delegateObj.IsFunctionBound(TestFunc1));
        EXPECT_TRUE(delegateObj.IsMethodBound(&obj, &TestObj::OnEvent));

        int numExecuted = delegateObj.Broadcast(args);
        EXPECT_EQ(numExecuted, 1);
        EXPECT_EQ(counter, 0) << "Unsubscribed function should not run";
        EXPECT_EQ(obj.callCount, 1);
    }



    //-----------------------------------------------------------------------------------------------------------------------
    // Test that returning true from an event stops the event from proceeding to later subscribers
    //
    TEST(EventSystemTests, StopOnTrueReturn)
    {
        StartupTest();

        int counter = 0;
        NamedProperties args;
        args.Set("counter", &counter);

        EventUtils::SubscribeEventCallbackFunction("TestEvent", TestFunc2); // returns true, consumes event
        EventUtils::SubscribeEventCallbackFunction("TestEvent", TestFunc1);

        int numCalled = EventUtils::FireEvent("TestEvent", args);

        // Only the first should be called
        EXPECT_EQ(counter, 1);
        EXPECT_EQ(numCalled, 1); // Both are registered, but only first executes

        ShutdownTest();
    }



    //-----------------------------------------------------------------------------------------------------------------------
    // Test that both the function and method versions of events work
    //
    TEST(EventSystemTests, FunctionAndMethodSubscribers)
    {
        StartupTest();

        int counter = 0;
        NamedProperties args;
        args.Set("counter", &counter);

        TestObj obj;
        obj.shouldReturn = true;

        g_eventSystem->SubscribeFunction("TestEvent", TestFunc1);
        g_eventSystem->SubscribeMethod<TestObj, bool (TestObj::*)(NamedProperties&)>("TestEvent", &obj, &TestObj::OnEvent);

        int numCalled = g_eventSystem->FireEvent("TestEvent", args);

        EXPECT_EQ(counter, 1);
        EXPECT_EQ(obj.callCount, 1);
        EXPECT_EQ(numCalled, 2);

        ShutdownTest();
    }



    //-----------------------------------------------------------------------------------------------------------------------
    // Test that EventDelegate supports function and method subscriptions and fires all correctly
    //
    TEST(EventSystemTests, EventDelegate_SubscribeAndFire)
    {
        StartupTest();

        // Setup
        int counter = 0;
        NamedProperties args;
        args.Set("counter", &counter);

        struct LocalObj
        {
            int callCount = 0;
            bool OnEvent(NamedProperties&) { ++callCount; return false; }
        } obj;

        EventDelegate delegateObj;
        delegateObj.SubscribeFunction(TestFunc1);
        delegateObj.SubscribeMethod<LocalObj, bool (LocalObj::*)(NamedProperties&)>(&obj, &LocalObj::OnEvent);

        // Fire the delegate multiple times to ensure both function and method are called each time
        int numBroadcasts = 3;
        for (int i = 0; i < numBroadcasts; ++i)
        {
            delegateObj.Broadcast(args);
        }

        // Validate
        EXPECT_EQ(counter, numBroadcasts); // TestFunc1 increments counter
        EXPECT_EQ(obj.callCount, numBroadcasts); // Method increments callCount

        // Cleanup
        ShutdownTest();
    }



    //-----------------------------------------------------------------------------------------------------------------------
    // Test that EventDelegate stops broadcasting to further subscribers when a subscriber returns true (consumes event)
    //
    TEST(EventSystemTests, EventDelegate_StopOnTrueReturn)
    {
        StartupTest();

        int counter = 0;
        NamedProperties args;
        args.Set("counter", &counter);

        // First function will consume the event (returns true), second should not be called
        EventDelegate delegateObj;
        delegateObj.SubscribeFunction(TestFunc2); // returns true, consumes event
        delegateObj.SubscribeFunction(TestFunc1); // should not be called

        int numExecuted = delegateObj.Broadcast(args);

        EXPECT_EQ(counter, 1); // Only TestFunc2 should increment counter
        EXPECT_EQ(numExecuted, 1); // Only TestFunc2 should increment counter

        ShutdownTest();
    }



    //-----------------------------------------------------------------------------------------------------------------------
    // Subscribers that change the delegate they're being broadcast from. Broadcast used to loop over m_subs directly, so
    // this invalidated the loop (and unsubscribing deleted the subscriber that was running).
    //
    struct ReentrantObj
    {
        EventDelegate* delegate = nullptr;
        ReentrantObj* toRemove = nullptr;   // unsubscribed when this one runs
        TestObj* toAdd = nullptr;           // subscribed when this one runs
        int callCount = 0;

        bool OnEvent(NamedProperties&)
        {
            ++callCount;
            if (toRemove)
            {
                delegate->UnsubscribeMethod(toRemove, &ReentrantObj::OnEvent);
                toRemove = nullptr;
            }
            if (toAdd)
            {
                // Enough subscriptions to force the vector to reallocate mid-broadcast
                for (int i = 0; i < 64; ++i)
                {
                    delegate->SubscribeFunction(TestFunc1);
                }
                delegate->SubscribeMethod(toAdd, &TestObj::OnEvent);
                toAdd = nullptr;
            }
            return false;
        }
    };



    //-----------------------------------------------------------------------------------------------------------------------
    TEST(EventSystemTests, EventDelegate_UnsubscribeSelfDuringBroadcast)
    {
        EventDelegate delegateObj;
        ReentrantObj first;
        ReentrantObj second;
        first.delegate = &delegateObj;
        first.toRemove = &first;
        delegateObj.SubscribeMethod(&first, &ReentrantObj::OnEvent);
        delegateObj.SubscribeMethod(&second, &ReentrantObj::OnEvent);

        NamedProperties args;
        EXPECT_EQ(delegateObj.Broadcast(args), 2);
        EXPECT_EQ(first.callCount, 1);
        EXPECT_EQ(second.callCount, 1); // still runs after the one before it removed itself

        EXPECT_EQ(delegateObj.Broadcast(args), 1);
        EXPECT_EQ(first.callCount, 1);
        EXPECT_EQ(second.callCount, 2);
    }



    //-----------------------------------------------------------------------------------------------------------------------
    TEST(EventSystemTests, EventDelegate_UnsubscribeLaterDuringBroadcast)
    {
        EventDelegate delegateObj;
        ReentrantObj first;
        ReentrantObj second;
        first.delegate = &delegateObj;
        first.toRemove = &second;
        delegateObj.SubscribeMethod(&first, &ReentrantObj::OnEvent);
        delegateObj.SubscribeMethod(&second, &ReentrantObj::OnEvent);

        NamedProperties args;
        EXPECT_EQ(delegateObj.Broadcast(args), 1);
        EXPECT_EQ(second.callCount, 0); // removed before its turn, so skipped
        EXPECT_FALSE(delegateObj.IsMethodBound(&second, &ReentrantObj::OnEvent));
    }



    //-----------------------------------------------------------------------------------------------------------------------
    TEST(EventSystemTests, EventDelegate_SubscribeDuringBroadcast)
    {
        EventDelegate delegateObj;
        ReentrantObj first;
        TestObj added;
        first.delegate = &delegateObj;
        first.toAdd = &added;
        delegateObj.SubscribeMethod(&first, &ReentrantObj::OnEvent);

        NamedProperties args;
        EXPECT_EQ(delegateObj.Broadcast(args), 1);
        EXPECT_EQ(added.callCount, 0); // new subscribers start with the next broadcast

        delegateObj.Broadcast(args);
        EXPECT_EQ(added.callCount, 1);
    }

}