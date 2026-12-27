// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/ECS/AdminSystem.h"
#include <gtest/gtest.h>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// AdminSystem (ECS) Tests
//
namespace TestAdminSystem
{
    //----------------------------------------------------------------------------------------------------------------------
    struct TestPosition
    {
        int m_x = 0;
    };

    struct TestOwnsMemory // Non-trivial component, like Daley's components with std::vector members
    {
        std::vector<int> m_values;
    };

    struct TestSparse
    {
        int m_value = 0;
    };

    struct TestTag {};

    struct TestLateStorage // Registered as a resource first, then given map storage
    {
        int m_value = 0;
    };



    //----------------------------------------------------------------------------------------------------------------------
    class AdminSystemTest : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            m_ecs = new AdminSystem();
            g_ecs = m_ecs;
            m_ecs->RegisterComponentArray<TestPosition>();
            m_ecs->RegisterComponentArray<TestOwnsMemory>();
            m_ecs->RegisterComponentMap<TestSparse>();
            m_ecs->RegisterTag<TestTag>();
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
    TEST_F(AdminSystemTest, MapComponent_RemoveThenAdd_StoresNewValue)
    {
        EntityID e = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestSparse>(e, TestSparse{ 1 });
        m_ecs->RemoveComponent<TestSparse>(e);
        EXPECT_FALSE(m_ecs->HasComponent<TestSparse>(e));

        m_ecs->AddComponent<TestSparse>(e, TestSparse{ 2 });
        ASSERT_NE(m_ecs->GetComponent<TestSparse>(e), nullptr);
        EXPECT_EQ(m_ecs->GetComponent<TestSparse>(e)->m_value, 2) << "Re-added map component should not keep the old value";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, MapComponent_RemoveByBitMask_ThenAdd_StoresNewValue)
    {
        EntityID e = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestSparse>(e, TestSparse{ 5 });
        m_ecs->RemoveComponent(e, m_ecs->GetComponentBitMask<TestSparse>());
        EXPECT_FALSE(m_ecs->HasComponent<TestSparse>(e));

        m_ecs->AddComponent<TestSparse>(e, TestSparse{ 6 });
        EXPECT_EQ(m_ecs->GetComponent<TestSparse>(e)->m_value, 6);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, RemoveByBitMask_ArrayAndTag_ClearStoredData)
    {
        EntityID e = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestOwnsMemory>(e, TestOwnsMemory{ { 7, 8, 9 } });
        m_ecs->AddComponent<TestTag>(e);

        m_ecs->RemoveComponent(e, m_ecs->GetComponentBitMask<TestOwnsMemory>());
        m_ecs->RemoveComponent(e, m_ecs->GetComponentBitMask<TestTag>());

        EXPECT_FALSE(m_ecs->HasComponent<TestOwnsMemory>(e));
        EXPECT_FALSE(m_ecs->HasComponent<TestTag>(e));
        EXPECT_TRUE(m_ecs->GetArrayStorage<TestOwnsMemory>()[e].m_values.empty()) << "Array slot should be reset";
        EXPECT_FALSE(m_ecs->GetTagStorage<TestTag>()[e]) << "Tag should be cleared";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, RemoveByBitMask_StorageRegisteredAfterBit_StillClearsData)
    {
        // RegisterResourceByType gives the type a bit with no storage. Registering storage later must still hook the
        // storage up to that existing bit, otherwise removing by bit leaves stale data behind.
        m_ecs->RegisterResourceByType<TestLateStorage>();
        BitMask bitBefore = m_ecs->GetComponentBitMask<TestLateStorage>();
        m_ecs->RegisterComponentMap<TestLateStorage>();
        EXPECT_EQ(m_ecs->GetComponentBitMask<TestLateStorage>(), bitBefore) << "Bit should not change when storage is added";

        EntityID e = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestLateStorage>(e, TestLateStorage{ 1 });
        m_ecs->RemoveComponent(e, bitBefore);
        EXPECT_TRUE(m_ecs->GetMapStorage<TestLateStorage>().m_data.empty());

        m_ecs->AddComponent<TestLateStorage>(e, TestLateStorage{ 2 });
        EXPECT_EQ(m_ecs->GetComponent<TestLateStorage>(e)->m_value, 2);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, Tag_RemoveComponent_ClearsTagStorage)
    {
        EntityID e = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestTag>(e);
        EXPECT_TRUE(m_ecs->GetTagStorage<TestTag>()[e]);

        m_ecs->RemoveComponent<TestTag>(e);
        EXPECT_FALSE(m_ecs->HasComponent<TestTag>(e));
        EXPECT_FALSE(m_ecs->GetTagStorage<TestTag>()[e]) << "Tag storage still reports the tag after RemoveComponent";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, ArrayComponent_OwningMemory_ReusedSlotStartsFresh)
    {
        EntityID first = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestOwnsMemory>(first, TestOwnsMemory{ { 1, 2, 3 } });
        EXPECT_TRUE(m_ecs->DestroyEntity(first));

        EntityID second = m_ecs->CreateEntity();
        ASSERT_EQ(second.GetIndex(), first.GetIndex()) << "Test expects the slot to be reused";

        TestOwnsMemory* comp = m_ecs->AddComponent<TestOwnsMemory>(second);
        ASSERT_NE(comp, nullptr);
        EXPECT_TRUE(comp->m_values.empty());

        comp->m_values = { 4, 5 };
        EXPECT_EQ(m_ecs->GetComponent<TestOwnsMemory>(second)->m_values.size(), 2u);
        // TearDown's Shutdown destroys the storage; with explicit destructor calls this destroyed each slot twice
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, IterateAll_IncludesLastEntitySlot)
    {
        EntityID last = m_ecs->CreateEntityInPlace((int) MAX_ENTITIES - 1);
        ASSERT_TRUE(m_ecs->IsValid(last));
        EntityID early = m_ecs->CreateEntityInPlace(5);
        m_ecs->AddComponent<TestPosition>(last, TestPosition{ 99 });
        m_ecs->AddComponent<TestPosition>(early, TestPosition{ 1 });

        std::vector<int> visited;
        for (GroupIter it = m_ecs->IterateAll<TestPosition>(); it.IsValid(); it.Next())
        {
            visited.push_back(it.m_currentIndex);
        }

        std::vector<int> expected = { 5, (int) MAX_ENTITIES - 1 };
        EXPECT_EQ(visited, expected);
        EXPECT_EQ(m_ecs->Count<TestPosition>(), 2);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, CreateEntityInPlace_OutOfRange_ReturnsInvalid)
    {
        EXPECT_FALSE(m_ecs->IsValid(m_ecs->CreateEntityInPlace(-1)));
        EXPECT_FALSE(m_ecs->IsValid(m_ecs->CreateEntityInPlace((int) MAX_ENTITIES)));
        EXPECT_EQ(m_ecs->NumEntities(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, DestroyedEntityID_InvalidAfterSlotReuse)
    {
        EntityID first = m_ecs->CreateEntity();
        m_ecs->DestroyEntity(first);
        EntityID second = m_ecs->CreateEntity();

        EXPECT_EQ(first.GetIndex(), second.GetIndex());
        EXPECT_NE(first, second);
        EXPECT_FALSE(m_ecs->IsValid(first)) << "Old ID must not refer to the new entity in the reused slot";
        EXPECT_TRUE(m_ecs->IsValid(second));
        EXPECT_FALSE(m_ecs->DestroyEntity(first));
        EXPECT_TRUE(m_ecs->IsValid(second)) << "Destroying the stale ID must not destroy the new entity";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, DestroyEntity_RemovesAllComponents)
    {
        EntityID e = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestPosition>(e, TestPosition{ 3 });
        m_ecs->AddComponent<TestSparse>(e, TestSparse{ 4 });
        m_ecs->AddComponent<TestTag>(e);
        m_ecs->DestroyEntity(e);

        EXPECT_EQ(m_ecs->Count<TestPosition>(), 0);
        EXPECT_EQ(m_ecs->Count<TestSparse>(), 0);
        EXPECT_FALSE(m_ecs->GetTagStorage<TestTag>()[e.GetIndex()]);
        EXPECT_TRUE(m_ecs->GetMapStorage<TestSparse>().m_data.empty());
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Saved IDs have to mean the same thing after loading: live ones valid, stale ones never valid again
    //
    TEST_F(AdminSystemTest, SerializeEntities_KeepsEntityIDs)
    {
        EntityID kept = m_ecs->CreateEntity();
        EntityID stale = m_ecs->CreateEntity();
        EntityID last = m_ecs->CreateEntity();
        m_ecs->DestroyEntity(stale);

        BinaryArchive writer;
        m_ecs->SerializeEntities(writer);

        // Change everything after saving
        m_ecs->DestroyAllEntities();
        for (int i = 0; i < 10; ++i)
        {
            m_ecs->CreateEntity();
        }

        BinaryArchive reader(writer.GetBytes());
        m_ecs->SerializeEntities(reader);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();

        EXPECT_EQ(m_ecs->NumEntities(), 2);
        EXPECT_TRUE(m_ecs->IsValid(kept));
        EXPECT_TRUE(m_ecs->IsValid(last));
        EXPECT_FALSE(m_ecs->IsValid(stale));

        // The slot the stale ID was in is reused, but under a new ID
        EntityID created = m_ecs->CreateEntity();
        EXPECT_EQ(created.GetIndex(), stale.GetIndex());
        EXPECT_NE(created, stale);
        EXPECT_FALSE(m_ecs->IsValid(stale));

        // Restored entities take components and show up when iterating
        m_ecs->AddComponent<TestPosition>(last, TestPosition{ 3 });
        EXPECT_EQ(m_ecs->Count<TestPosition>(), 1);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // The same as if it had been destroyed before saving, but it stays in this world
    //
    TEST_F(AdminSystemTest, SerializeEntities_LeavesOutEntities)
    {
        EntityID kept = m_ecs->CreateEntity();
        EntityID leftOut = m_ecs->CreateEntity();

        BinaryArchive writer;
        m_ecs->SerializeEntities(writer, { leftOut });
        EXPECT_TRUE(m_ecs->IsValid(leftOut));

        BinaryArchive reader(writer.GetBytes());
        m_ecs->SerializeEntities(reader);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();
        EXPECT_EQ(m_ecs->NumEntities(), 1);
        EXPECT_TRUE(m_ecs->IsValid(kept));
        EXPECT_FALSE(m_ecs->IsValid(leftOut));

        EntityID created = m_ecs->CreateEntity();
        EXPECT_EQ(created.GetIndex(), leftOut.GetIndex());
        EXPECT_NE(created, leftOut);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, SerializeEntities_SameWorldGivesSameBytes)
    {
        m_ecs->DestroyEntity(m_ecs->CreateEntity());
        m_ecs->CreateEntity();

        BinaryArchive writer;
        m_ecs->SerializeEntities(writer);
        BinaryArchive reader(writer.GetBytes());
        m_ecs->SerializeEntities(reader);
        BinaryArchive rewriter;
        m_ecs->SerializeEntities(rewriter);

        EXPECT_EQ(writer.GetBytes(), rewriter.GetBytes());
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AdminSystemTest, GetStorage_WorksForAnyKindOfStorage)
    {
        EntityID e = m_ecs->CreateEntity();
        m_ecs->AddComponent<TestPosition>(e, TestPosition{ 3 });
        m_ecs->AddComponent<TestSparse>(e, TestSparse{ 4 });

        EXPECT_EQ(m_ecs->GetStorage<TestPosition>()[e].m_x, 3);
        EXPECT_EQ(m_ecs->GetStorage<TestSparse>()[e].m_value, 4);

        // It's the real storage, not a copy
        m_ecs->GetStorage<TestSparse>()[e].m_value = 5;
        EXPECT_EQ(m_ecs->GetComponent<TestSparse>(e)->m_value, 5);
    }
}
