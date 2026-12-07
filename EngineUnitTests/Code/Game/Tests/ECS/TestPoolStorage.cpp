// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/ComponentStorage.h"
#include <gtest/gtest.h>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// PoolStorage Tests
//
namespace TestPoolStorage
{
    //----------------------------------------------------------------------------------------------------------------------
    struct TestPooled
    {
        int m_value = 0;
        std::vector<int> m_owned; // Non-trivial, to check that destroyed and cleared slots really are reset
    };

    using SmallPool = PoolStorage<TestPooled, 4>; // Small chunks so the tests can cross chunk boundaries



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, Empty_GetReturnsNull)
    {
        SmallPool pool;
        EXPECT_EQ(pool.Get(0), nullptr);
        EXPECT_EQ(pool.Get(5), nullptr);
        EXPECT_EQ(pool.GetCapacity(), 0u);
        EXPECT_EQ(pool.GetNumComponents(), 0u);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, Add_ThenGet_ReturnsValue)
    {
        SmallPool pool;
        pool.Add(7, TestPooled{ 42, {} });

        ASSERT_NE(pool.Get(7), nullptr);
        EXPECT_EQ(pool.Get(7)->m_value, 42);
        EXPECT_EQ(pool[7].m_value, 42);
        EXPECT_EQ(pool[EntityID(7)].m_value, 42);
        EXPECT_EQ(pool.Get(6), nullptr);
        EXPECT_EQ(pool.GetNumComponents(), 1u);
        EXPECT_EQ(pool.GetCapacity(), 4u);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, AddDefault_ResetsToDefault)
    {
        SmallPool pool;
        pool.Add(1, TestPooled{ 3, { 1 } });
        pool.Add(1);
        EXPECT_EQ(pool[1].m_value, 0);
        EXPECT_TRUE(pool[1].m_owned.empty());
        EXPECT_EQ(pool.GetNumComponents(), 1u);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, AddExisting_OverwritesInPlace)
    {
        SmallPool pool;
        TestPooled* first = pool.Add(3, TestPooled{ 1, {} });
        TestPooled* second = pool.Add(3, TestPooled{ 2, {} });

        EXPECT_EQ(first, second) << "Re-adding should reuse the entity's slot";
        EXPECT_EQ(pool[3].m_value, 2);
        EXPECT_EQ(pool.GetNumComponents(), 1u);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, Destroy_RemovesAndResetsSlot)
    {
        SmallPool pool;
        TestPooled* component = pool.Add(2, TestPooled{ 9, { 1, 2, 3 } });
        pool.Destroy(2);

        EXPECT_EQ(pool.Get(2), nullptr);
        EXPECT_EQ(pool.GetNumComponents(), 0u);
        EXPECT_EQ(component->m_value, 0) << "Destroyed slot should be reset to a default value";
        EXPECT_TRUE(component->m_owned.empty());

        pool.Destroy(2); // Destroying again, or destroying an entity without the component, does nothing
        pool.Destroy(10);
        EXPECT_EQ(pool.GetNumComponents(), 0u);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, DestroyThenAdd_ReusesSlotWithoutGrowing)
    {
        SmallPool pool;
        for (int i = 0; i < 4; ++i)
        {
            pool.Add(i, TestPooled{ i, {} });
        }
        EXPECT_EQ(pool.GetCapacity(), 4u);

        TestPooled* freed = pool.Get(1);
        pool.Destroy(1);
        TestPooled* reused = pool.Add(100, TestPooled{ 5, {} });

        EXPECT_EQ(freed, reused) << "A new component should take the freed slot";
        EXPECT_EQ(pool.GetCapacity(), 4u) << "Reusing a slot should not add a chunk";
        EXPECT_EQ(pool[100].m_value, 5);
        EXPECT_EQ(pool.Get(1), nullptr);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, GrowingPastAChunk_KeepsExistingAddresses)
    {
        SmallPool pool;
        std::vector<TestPooled*> addresses;
        for (int i = 0; i < 4; ++i)
        {
            addresses.push_back(pool.Add(i, TestPooled{ i * 10, {} }));
        }

        for (int i = 4; i < 13; ++i) // Adds 3 more chunks
        {
            pool.Add(i, TestPooled{ i * 10, {} });
        }

        EXPECT_EQ(pool.GetCapacity(), 16u);
        EXPECT_EQ(pool.GetNumComponents(), 13u);
        for (int i = 0; i < 4; ++i)
        {
            EXPECT_EQ(pool.Get(i), addresses[i]) << "Components must not move when the pool grows";
            EXPECT_EQ(addresses[i]->m_value, i * 10);
        }
        for (int i = 4; i < 13; ++i)
        {
            EXPECT_EQ(pool[i].m_value, i * 10);
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, Clear_RemovesAllAndKeepsCapacity)
    {
        SmallPool pool;
        for (int i = 0; i < 6; ++i)
        {
            pool.Add(i * 3, TestPooled{ i, { i } });
        }
        TestPooled* address = pool.Get(3);

        pool.Clear();

        EXPECT_EQ(pool.GetNumComponents(), 0u);
        EXPECT_EQ(pool.GetCapacity(), 8u) << "Clear keeps the chunks so refilling doesn't allocate";
        for (int i = 0; i < 6; ++i)
        {
            EXPECT_EQ(pool.Get(i * 3), nullptr);
        }
        EXPECT_EQ(address->m_value, 0);
        EXPECT_TRUE(address->m_owned.empty());

        for (int i = 0; i < 8; ++i) // Refill to capacity without growing
        {
            pool.Add(i, TestPooled{ i, {} });
        }
        EXPECT_EQ(pool.GetCapacity(), 8u);
        EXPECT_EQ(pool.GetNumComponents(), 8u);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST(PoolStorage, LastEntityIndex_Works)
    {
        SmallPool pool;
        int lastIndex = (int) MAX_ENTITIES - 1;
        pool.Add(lastIndex, TestPooled{ 77, {} });
        EXPECT_EQ(pool[lastIndex].m_value, 77);
        pool.Destroy(lastIndex);
        EXPECT_EQ(pool.Get(lastIndex), nullptr);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Through the AdminSystem, the way games use it
    //
    struct TestPooledComponent
    {
        int m_value = 0;
    };

    struct TestArrayComponent
    {
        int m_value = 0;
    };



    //----------------------------------------------------------------------------------------------------------------------
    class PoolStorageEcsTest : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            m_ecs = new AdminSystem();
            g_ecs = m_ecs;
            m_ecs->RegisterComponentArray<TestArrayComponent>();
            m_ecs->RegisterComponentPool<TestPooledComponent>();
            m_ecs->Startup();
        }

        void TearDown() override
        {
            m_ecs->Shutdown();
            delete m_ecs;
            m_ecs = nullptr;
            g_ecs = nullptr;
        }

        AdminSystem* m_ecs = nullptr;
    };



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(PoolStorageEcsTest, AddRemoveAndDestroyEntity)
    {
        EntityID a = m_ecs->CreateEntity();
        EntityID b = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestArrayComponent>(a, TestArrayComponent{ 1 });
        m_ecs->AddComponent<TestArrayComponent>(b, TestArrayComponent{ 2 });
        m_ecs->AddComponent<TestPooledComponent>(b, TestPooledComponent{ 20 });

        EXPECT_FALSE(m_ecs->HasComponent<TestPooledComponent>(a));
        EXPECT_TRUE(m_ecs->HasComponent<TestPooledComponent>(b));
        EXPECT_EQ(m_ecs->GetComponent<TestPooledComponent>(b)->m_value, 20);
        EXPECT_EQ(m_ecs->GetPoolStorage<TestPooledComponent>()[b].m_value, 20);
        EXPECT_EQ(m_ecs->Count<TestPooledComponent>(), 1);

        m_ecs->RemoveComponent<TestPooledComponent>(b);
        EXPECT_FALSE(m_ecs->HasComponent<TestPooledComponent>(b));
        EXPECT_EQ(m_ecs->GetPoolStorage<TestPooledComponent>().GetNumComponents(), 0u);

        m_ecs->AddComponent<TestPooledComponent>(a, TestPooledComponent{ 10 });
        m_ecs->DestroyEntity(a);
        EXPECT_EQ(m_ecs->Count<TestPooledComponent>(), 0);
        EXPECT_EQ(m_ecs->GetPoolStorage<TestPooledComponent>().GetNumComponents(), 0u);
    }
}
