// Bradley Christensen 2022-2025
#include "pch.h"
#include "Engine/DataStructures/BitArray.h"
#include <gtest/gtest.h>
#include <random>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// Bit Array Tests
//
namespace TestBitArray
{

    //----------------------------------------------------------------------------------------------------------------------
    // Basic construction and size
    //
    TEST(BitArray, ConstructionAndSize)
    {
        BitArray<16> arr;
        EXPECT_EQ(arr.Size(), 16);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test Set, Unset, Get, operator[]
    //
    TEST(BitArray, SetUnsetGetOperator)
    {
        BitArray<8> arr;
        for (int i = 0; i < arr.Size(); ++i)
        {
            EXPECT_FALSE(arr.Get(i));
            EXPECT_FALSE(arr[i]);
        }
        arr.Set(3);
        EXPECT_TRUE(arr.Get(3));
        EXPECT_TRUE(arr[3]);
        arr.Unset(3);
        EXPECT_FALSE(arr.Get(3));
        EXPECT_FALSE(arr[3]);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test SetAll
    //
    TEST(BitArray, SetAll)
    {
        BitArray<10> arr;
        arr.SetAll(true);
        for (int i = 0; i < arr.Size(); ++i)
        {
            EXPECT_TRUE(arr.Get(i));
        }
        arr.SetAll(false);
        for (int i = 0; i < arr.Size(); ++i)
        {
            EXPECT_FALSE(arr.Get(i));
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test Flip
    //
    TEST(BitArray, Flip)
    {
        BitArray<5> arr;
        EXPECT_TRUE(arr.Flip(2));
        EXPECT_TRUE(arr.Get(2));
        EXPECT_FALSE(arr.Flip(2));
        EXPECT_FALSE(arr.Get(2));
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test GetFirstUnsetIndex and GetFirstSetIndex
    //
    TEST(BitArray, GetFirstUnsetAndSetIndex)
    {
        BitArray<8> arr(true);

		int unsetIdx = arr.GetFirstUnsetIndex();
        EXPECT_EQ(unsetIdx, -1);
        arr.Unset(5);

        unsetIdx = arr.GetFirstUnsetIndex();
        EXPECT_EQ(unsetIdx, 5);

        arr.SetAll(false);
        int firstSetIdx = arr.GetFirstSetIndex();
        EXPECT_EQ(firstSetIdx, -1);

        arr.Set(4);
        firstSetIdx = arr.GetFirstSetIndex();
        EXPECT_EQ(firstSetIdx, 4);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test GetNextUnsetIndex and SetNextUnsetIndex
    //
    TEST(BitArray, GetNextUnsetAndSetNextUnsetIndex)
    {
        BitArray<8> arr(true);
        arr.Unset(2);
        arr.Unset(5);
        EXPECT_EQ(arr.GetNextUnsetIndex(0), 2);
        EXPECT_EQ(arr.GetNextUnsetIndex(3), 5);
        EXPECT_EQ(arr.GetNextUnsetIndex(6), -1);
        int idx = arr.SetNextUnsetIndex(0);
        EXPECT_EQ(idx, 2);
        EXPECT_TRUE(arr.Get(2));
        idx = arr.SetNextUnsetIndex(0);
        EXPECT_EQ(idx, 5);
        EXPECT_TRUE(arr.Get(5));
        idx = arr.SetNextUnsetIndex(0);
        EXPECT_EQ(idx, -1);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test GetNextSetIndex
    //
    TEST(BitArray, GetNextSetIndex)
    {
        BitArray<8> arr;
        arr.Set(1);
        arr.Set(6);
        EXPECT_EQ(arr.GetNextSetIndex(0), 1);
        EXPECT_EQ(arr.GetNextSetIndex(2), 6);
        EXPECT_EQ(arr.GetNextSetIndex(7), -1);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test CountSetBits
    //
    TEST(BitArray, CountSetBits)
    {
        BitArray<16> arr;
        EXPECT_EQ(arr.CountSetBits(), 0);
        arr.Set(0);
        arr.Set(5);
        arr.Set(15);
        EXPECT_EQ(arr.CountSetBits(), 3);
        arr.SetAll(true);
        EXPECT_EQ(arr.CountSetBits(), 16);
        arr.SetAll(false);
        EXPECT_EQ(arr.CountSetBits(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test trailing bits are handled correctly (size not multiple of 8/64)
    //
    TEST(BitArray, TrailingBits)
    {
        BitArray<70> arr;
        arr.SetAll(true);
        EXPECT_EQ(arr.CountSetBits(), 70);
        arr.SetAll(false);
        EXPECT_EQ(arr.CountSetBits(), 0);

        // Set first and last bits, check
        arr.Set(0);
        arr.Set(69);
        EXPECT_TRUE(arr.Get(0));
        EXPECT_TRUE(arr.Get(69));
        EXPECT_EQ(arr.CountSetBits(), 2);

        // Unset first, check only last is set
        arr.Unset(0);
        EXPECT_FALSE(arr.Get(0));
        EXPECT_TRUE(arr.Get(69));
        EXPECT_EQ(arr.CountSetBits(), 1);

        // Unset last, check none set
        arr.Unset(69);
        EXPECT_FALSE(arr.Get(69));
        EXPECT_EQ(arr.CountSetBits(), 0);

        // Set all except last, check
        arr.SetAll(true);
        arr.Unset(69);
        EXPECT_EQ(arr.CountSetBits(), 69);
        EXPECT_FALSE(arr.Get(69));
        EXPECT_TRUE(arr.Get(68));

        // Set only the last bit, check GetFirstSetIndex and GetFirstUnsetIndex
        arr.SetAll(false);
        arr.Set(69);
        EXPECT_EQ(arr.GetFirstSetIndex(), 69);
        EXPECT_EQ(arr.GetFirstUnsetIndex(), 0);
        arr.Set(0);
        EXPECT_EQ(arr.GetFirstSetIndex(), 0);
        arr.Unset(0);
        EXPECT_EQ(arr.GetFirstSetIndex(), 69);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Stress test: Set and unset all bits in a large array
    //
    TEST(BitArray, StressSetUnsetAll)
    {
        constexpr int N = 10000;
        BitArray<N> arr;

        // Set all bits one by one
        for (int i = 0; i < N; ++i)
        {
            arr.Set(i);
            EXPECT_TRUE(arr.Get(i));
        }
        EXPECT_EQ(arr.CountSetBits(), N);

        // Unset all bits one by one
        for (int i = 0; i < N; ++i)
        {
            arr.Unset(i);
            EXPECT_FALSE(arr.Get(i));
        }
        EXPECT_EQ(arr.CountSetBits(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Stress test: Randomly set and unset bits
    //
    TEST(BitArray, StressRandomSetUnset)
    {
        constexpr int N = 10000;
        BitArray<N> arr;
        std::mt19937 rng(12345);
        std::uniform_int_distribution<int> dist(0, N - 1);

        // Randomly set 5000 bits
        std::vector<bool> ref(N, false);
        for (int i = 0; i < 5000; ++i)
        {
            int idx = dist(rng);
            arr.Set(idx);
            ref[idx] = true;
        }
        // Check correctness
        for (int i = 0; i < N; ++i)
        {
            EXPECT_EQ(arr.Get(i), ref[i]);
        }

        // Randomly unset 3000 bits
        for (int i = 0; i < 3000; ++i)
        {
            int idx = dist(rng);
            arr.Unset(idx);
            ref[idx] = false;
        }
        // Check correctness
        for (int i = 0; i < N; ++i)
        {
            EXPECT_EQ(arr.Get(i), ref[i]);
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Stress test: Flip bits randomly
    //
    TEST(BitArray, StressRandomFlip)
    {
        constexpr int N = 10000;
        BitArray<N> arr;
        std::mt19937 rng(54321);
        std::uniform_int_distribution<int> dist(0, N - 1);

        std::vector<bool> ref(N, false);
        for (int i = 0; i < 10000; ++i)
        {
            int idx = dist(rng);
            bool newVal = arr.Flip(idx);
            ref[idx] = !ref[idx];
            EXPECT_EQ(newVal, ref[idx]);
        }
        // Check correctness
        for (int i = 0; i < N; ++i)
        {
            EXPECT_EQ(arr.Get(i), ref[i]);
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Stress test: SetNextUnsetIndex and GetNextUnsetIndex
    //
    TEST(BitArray, StressSetNextUnsetIndex)
    {
        constexpr int N = 75;
        BitArray<N> arr;
        arr.SetAll(false);

        // Set all bits using SetNextUnsetIndex
        int count = 0;
        int idx = arr.SetNextUnsetIndex(0);
        while (idx != -1)
        {
            ++count;
            idx = arr.SetNextUnsetIndex(0);
        }
        EXPECT_EQ(count, N);
        EXPECT_EQ(arr.CountSetBits(), N);

        // Unset all bits using Unset
        for (int i = 0; i < N; ++i)
        {
            arr.Unset(i);
        }
        EXPECT_EQ(arr.CountSetBits(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: Fill and empty a 1000-bit BitArray
    //
    TEST(BitArray, FillAndEmpty1000Bits)
    {
        constexpr int N = 1000;
        BitArray<N> arr;

        // Initially all bits should be unset
        for (int i = 0; i < N; ++i)
        {
            EXPECT_FALSE(arr.Get(i));
        }
        EXPECT_EQ(arr.CountSetBits(), 0);

        // Set all bits
        arr.SetAll(true);
        for (int i = 0; i < N; ++i)
        {
            EXPECT_TRUE(arr.Get(i));
        }
        EXPECT_EQ(arr.CountSetBits(), N);

        // Unset all bits
        arr.SetAll(false);
        for (int i = 0; i < N; ++i)
        {
            EXPECT_FALSE(arr.Get(i));
        }
        EXPECT_EQ(arr.CountSetBits(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: BitArray with size divisible by 64 (or 32) and edge bit operations
    //
    TEST(BitArray, DivisibleByWordSize)
    {
        constexpr int N = 1024; 

        BitArray<N> arr;

        // Set first and last bits
        arr.Set(0);
        arr.Set(N - 1);
        EXPECT_TRUE(arr.Get(0));
        EXPECT_TRUE(arr.Get(N - 1));
        EXPECT_EQ(arr.CountSetBits(), 2);

        // Unset first, check only last is set
        arr.Unset(0);
        EXPECT_FALSE(arr.Get(0));
        EXPECT_TRUE(arr.Get(N - 1));
        EXPECT_EQ(arr.CountSetBits(), 1);

        // Unset last, check none set
        arr.Unset(N - 1);
        EXPECT_FALSE(arr.Get(N - 1));
        EXPECT_EQ(arr.CountSetBits(), 0);

        // Set all, then unset all, check
        arr.SetAll(true);
        EXPECT_EQ(arr.CountSetBits(), N);
        arr.SetAll(false);
        EXPECT_EQ(arr.CountSetBits(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: BitArray copy and assignment
    //
    TEST(BitArray, CopyAndAssignment)
    {
        constexpr int N = 128;
        BitArray<N> arr1;
        arr1.SetAll(true);
        arr1.Unset(5);
        arr1.Unset(127);

        // Copy constructor
        BitArray<N> arr2 = arr1;
        for (int i = 0; i < N; ++i)
        {
            EXPECT_EQ(arr1.Get(i), arr2.Get(i));
        }

        // Assignment operator
        BitArray<N> arr3;
        arr3.SetAll(false);
        arr3 = arr1;
        for (int i = 0; i < N; ++i)
        {
            EXPECT_EQ(arr1.Get(i), arr3.Get(i));
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: BitArray operator[] const and non-const
    //
    TEST(BitArray, OperatorBracket)
    {
        constexpr int N = 32;
        BitArray<N> arr;
        for (int i = 0; i < N; ++i)
        {
            EXPECT_FALSE(arr[i]);
            arr.Set(i);
            EXPECT_TRUE(arr[i]);
        }
        arr.SetAll(false);
        for (int i = 0; i < N; ++i)
        {
            EXPECT_FALSE(arr[i]);
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: TrySet always sets the bit, and returns true only if it wasn't already set. Uses a size spanning two
    // words, so the bits on either side of a word boundary are covered.
    //
    TEST(BitArray, TrySet)
    {
        constexpr int N = 130;
        BitArray<N> arr;

        EXPECT_TRUE(arr.TrySet(5));
        EXPECT_TRUE(arr.Get(5));
        EXPECT_FALSE(arr.Get(4));
        EXPECT_FALSE(arr.Get(6));

        EXPECT_FALSE(arr.TrySet(5));
        EXPECT_TRUE(arr.Get(5));

        // Bit set by Set, not TrySet
        arr.Set(64);
        EXPECT_FALSE(arr.TrySet(64));

        // Either side of the boundary between the first and second words
        EXPECT_TRUE(arr.TrySet(63));
        EXPECT_TRUE(arr.TrySet(65));
        EXPECT_TRUE(arr.TrySet(N - 1));
        EXPECT_FALSE(arr.TrySet(N - 1));

        EXPECT_EQ(arr.CountSetBits(), 5);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: SetBits visits nothing on an empty array
    //
    TEST(BitArray, SetBitsEmpty)
    {
        BitArray<200> arr;
        int numVisited = 0;
        for (int index : arr.SetBits())
        {
            (void) index;
            ++numVisited;
        }
        EXPECT_EQ(numVisited, 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: SetBits visits exactly the set bits, in order, including the first and last bits, either side of a row
    // boundary, and across rows with nothing set
    //
    TEST(BitArray, SetBitsVisitsSetBitsInOrder)
    {
        constexpr int N = 300; // 5 rows on 64 bit, the last one partial
        BitArray<N> arr;
        std::vector<int> expected = { 0, 1, 63, 64, 65, 250, N - 1 }; // rows 2 and 3 have nothing set
        for (int index : expected)
        {
            arr.Set(index);
        }

        std::vector<int> visited;
        for (int index : arr.SetBits())
        {
            visited.push_back(index);
        }
        EXPECT_EQ(visited, expected);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: SetBits on a full array visits every index once, and doesn't visit the unused bits past the end of the last row
    //
    TEST(BitArray, SetBitsAllSet)
    {
        constexpr int N = 130;
        BitArray<N> arr(true);
        int expectedIndex = 0;
        for (int index : arr.SetBits())
        {
            EXPECT_EQ(index, expectedIndex);
            ++expectedIndex;
        }
        EXPECT_EQ(expectedIndex, N);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Test: SetBits matches the GetNextSetIndex loop it replaces, on random bits
    //
    TEST(BitArray, SetBitsMatchesGetNextSetIndex)
    {
        constexpr int N = 1000;
        BitArray<N> arr;
        std::mt19937 rng(12345);
        std::uniform_int_distribution<int> coinFlip(0, 3);
        for (int i = 0; i < N; ++i)
        {
            if (coinFlip(rng) == 0)
            {
                arr.Set(i);
            }
        }

        std::vector<int> fromGetNext;
        for (int index = arr.GetNextSetIndex(0); index != -1; index = arr.GetNextSetIndex(index + 1))
        {
            fromGetNext.push_back(index);
        }

        std::vector<int> fromIterator;
        for (int index : arr.SetBits())
        {
            fromIterator.push_back(index);
        }
        EXPECT_EQ(fromIterator, fromGetNext);
        EXPECT_EQ((int) fromIterator.size(), arr.CountSetBits());
    }


}
