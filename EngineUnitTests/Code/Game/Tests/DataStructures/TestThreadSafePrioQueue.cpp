// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/DataStructures/ThreadSafePrioQueue.h"
#include <gtest/gtest.h>
#include <algorithm>
#include <chrono>
#include <random>
#include <thread>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// Thread Safe Priority Queue Tests
//
// Lower priority value comes out first (same convention as Job::m_priority)
//
namespace TestThreadSafePrioQueue
{
    //----------------------------------------------------------------------------------------------------------------------
    struct Item
    {
        explicit Item(int priority) : m_priority(priority) {}
        bool operator<(Item const& rhs) const { return m_priority < rhs.m_priority; }
        int m_priority = 0;
    };



    //----------------------------------------------------------------------------------------------------------------------
    std::vector<int> PopAllPriorities(ThreadSafePrioQueue<Item>& queue)
    {
        std::vector<int> result;
        while (Item* item = queue.Pop(false))
        {
            result.push_back(item->m_priority);
        }
        return result;
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Items are stored in an array so their addresses and priorities both ascend. A queue that compares pointers
    // instead of the items pops the highest address first, which here is the highest priority value: the wrong order.
    //
    TEST(ThreadSafePrioQueueTests, PopsLowestPriorityFirst_NotAddressOrder)
    {
        std::vector<Item> items;
        for (int i = 0; i < 10; ++i)
        {
            items.emplace_back(i + 1);
        }

        ThreadSafePrioQueue<Item> queue;
        for (Item& item : items)
        {
            queue.Push(&item);
        }

        std::vector<int> popped = PopAllPriorities(queue);
        std::vector<int> expected = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
        EXPECT_EQ(popped, expected);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(ThreadSafePrioQueueTests, RandomPushOrder_PopsSorted)
    {
        std::mt19937 rng(42);
        std::vector<Item> items;
        for (int i = 0; i < 200; ++i)
        {
            items.emplace_back(static_cast<int>(rng() % 50) - 25);
        }

        std::vector<Item*> pushOrder;
        for (Item& item : items)
        {
            pushOrder.push_back(&item);
        }
        std::shuffle(pushOrder.begin(), pushOrder.end(), rng);

        ThreadSafePrioQueue<Item> queue;
        for (Item* item : pushOrder)
        {
            queue.Push(item);
        }

        std::vector<int> popped = PopAllPriorities(queue);
        ASSERT_EQ(popped.size(), items.size());
        EXPECT_TRUE(std::is_sorted(popped.begin(), popped.end()));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(ThreadSafePrioQueueTests, EraseKeepsPriorityOrder)
    {
        std::mt19937 rng(7);
        std::vector<Item> items;
        for (int i = 0; i < 50; ++i)
        {
            items.emplace_back(static_cast<int>(rng() % 100));
        }

        ThreadSafePrioQueue<Item> queue;
        for (Item& item : items)
        {
            queue.Push(&item);
        }

        // Erase every item with an odd priority, the way JobSystem cancels jobs
        int numErased = 0;
        queue.Lock();
        for (auto it = queue.begin(); it != queue.end();)
        {
            if ((*it)->m_priority % 2 != 0)
            {
                it = queue.erase(it);
                ++numErased;
                it = queue.begin(); // erase re-heapifies, so restart
            }
            else
            {
                ++it;
            }
        }
        queue.Unlock();

        std::vector<int> popped = PopAllPriorities(queue);
        EXPECT_EQ((int) popped.size() + numErased, (int) items.size());
        EXPECT_TRUE(std::is_sorted(popped.begin(), popped.end()));
        for (int priority : popped)
        {
            EXPECT_EQ(priority % 2, 0);
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(ThreadSafePrioQueueTests, NonBlockingPopOnEmpty_ReturnsNull)
    {
        ThreadSafePrioQueue<Item> queue;
        EXPECT_TRUE(queue.IsEmpty());
        EXPECT_EQ(queue.Pop(false), nullptr);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(ThreadSafePrioQueueTests, QuitWakesBlockingPop)
    {
        ThreadSafePrioQueue<Item> queue;
        Item* result = reinterpret_cast<Item*>(1);
        std::thread waiter([&] { result = queue.Pop(true); });

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        queue.Quit();
        waiter.join();

        EXPECT_EQ(result, nullptr);
    }
}
