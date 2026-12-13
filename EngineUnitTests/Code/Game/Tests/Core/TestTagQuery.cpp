// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/TagQuery.h"
#include <gtest/gtest.h>
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
// TagQuery Unit Tests
//
namespace TestTagQuery
{
    // Arbitrary tag bits. The walkable tests use the same bits as Daley's TileTag.
    constexpr uint8_t TAG_A = 1 << 0;
    constexpr uint8_t TAG_B = 1 << 1;
    constexpr uint8_t TAG_C = 1 << 2;
    constexpr uint8_t TAG_D = 1 << 3;

    constexpr uint8_t TILE_VISIBLE = 1 << 0;
    constexpr uint8_t TILE_SOLID = 1 << 1;
    constexpr uint8_t TILE_GOAL = 1 << 3;
    constexpr uint8_t TILE_PATH = 1 << 4;
    constexpr uint8_t TILE_BLOCKS_TOWERS = 1 << 5;



    //------------------------------------------------------------------------------------------------------------------
    // Test: A default query has no requirements, so every tag combination passes
    //
    TEST(TagQuery, EmptyQueryMatchesEverything)
    {
        TagQuery query;
        EXPECT_EQ(query.m_queryOp, TagQueryOp::All);
        for (int tags = 0; tags <= 0xFF; ++tags)
        {
            EXPECT_TRUE(query.Resolve(static_cast<uint8_t>(tags))) << "tags = " << tags;
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: m_hasAnyTags passes when at least one of its tags is present
    //
    TEST(TagQuery, HasAny)
    {
        TagQuery query;
        query.m_hasAnyTags = TAG_A | TAG_B;

        EXPECT_FALSE(query.Resolve(0));
        EXPECT_TRUE(query.Resolve(TAG_A));
        EXPECT_TRUE(query.Resolve(TAG_B));
        EXPECT_TRUE(query.Resolve(TAG_A | TAG_B));
        EXPECT_FALSE(query.Resolve(TAG_C));
        EXPECT_TRUE(query.Resolve(TAG_B | TAG_C));
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: m_doesNotHaveAnyTags fails when any of its tags is present
    //
    TEST(TagQuery, DoesNotHaveAny)
    {
        TagQuery query;
        query.m_doesNotHaveAnyTags = TAG_A | TAG_B;

        EXPECT_TRUE(query.Resolve(0));
        EXPECT_FALSE(query.Resolve(TAG_A));
        EXPECT_FALSE(query.Resolve(TAG_B));
        EXPECT_FALSE(query.Resolve(TAG_A | TAG_B));
        EXPECT_TRUE(query.Resolve(TAG_C));
        EXPECT_FALSE(query.Resolve(TAG_A | TAG_C));
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: m_hasAllTags passes only when every one of its tags is present
    //
    TEST(TagQuery, HasAll)
    {
        TagQuery query;
        query.m_hasAllTags = TAG_A | TAG_B;

        EXPECT_FALSE(query.Resolve(0));
        EXPECT_FALSE(query.Resolve(TAG_A));
        EXPECT_FALSE(query.Resolve(TAG_B));
        EXPECT_TRUE(query.Resolve(TAG_A | TAG_B));
        EXPECT_TRUE(query.Resolve(TAG_A | TAG_B | TAG_C));
        EXPECT_FALSE(query.Resolve(TAG_A | TAG_C));
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: m_doesNotHaveAllTags fails only when every one of its tags is present
    //
    TEST(TagQuery, DoesNotHaveAll)
    {
        TagQuery query;
        query.m_doesNotHaveAllTags = TAG_A | TAG_B;

        EXPECT_TRUE(query.Resolve(0));
        EXPECT_TRUE(query.Resolve(TAG_A));
        EXPECT_TRUE(query.Resolve(TAG_B));
        EXPECT_FALSE(query.Resolve(TAG_A | TAG_B));
        EXPECT_FALSE(query.Resolve(TAG_A | TAG_B | TAG_C));
        EXPECT_TRUE(query.Resolve(TAG_A | TAG_C));
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: With a single tag, hasAny and hasAll mean the same thing, as do doesNotHaveAny and doesNotHaveAll
    //
    TEST(TagQuery, SingleTagCategoriesAgree)
    {
        TagQuery hasAny;
        hasAny.m_hasAnyTags = TAG_C;
        TagQuery hasAll;
        hasAll.m_hasAllTags = TAG_C;
        TagQuery doesNotHaveAny;
        doesNotHaveAny.m_doesNotHaveAnyTags = TAG_C;
        TagQuery doesNotHaveAll;
        doesNotHaveAll.m_doesNotHaveAllTags = TAG_C;

        for (int tags = 0; tags <= 0xFF; ++tags)
        {
            uint8_t t = static_cast<uint8_t>(tags);
            EXPECT_EQ(hasAny.Resolve(t), hasAll.Resolve(t)) << "tags = " << tags;
            EXPECT_EQ(doesNotHaveAny.Resolve(t), doesNotHaveAll.Resolve(t)) << "tags = " << tags;
            EXPECT_NE(hasAny.Resolve(t), doesNotHaveAny.Resolve(t)) << "tags = " << tags;
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: TagQueryOp::All needs every set category to pass
    //
    TEST(TagQuery, AllOpCombinesCategories)
    {
        TagQuery query;
        query.m_queryOp = TagQueryOp::All;
        query.m_hasAllTags = TAG_A;
        query.m_hasAnyTags = TAG_B | TAG_C;
        query.m_doesNotHaveAnyTags = TAG_D;

        EXPECT_FALSE(query.Resolve(TAG_A));                 // Missing B or C
        EXPECT_FALSE(query.Resolve(TAG_B));                 // Missing A
        EXPECT_TRUE(query.Resolve(TAG_A | TAG_B));
        EXPECT_TRUE(query.Resolve(TAG_A | TAG_C));
        EXPECT_FALSE(query.Resolve(TAG_A | TAG_B | TAG_D)); // Has D
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: TagQueryOp::Any passes when any category passes, with all four categories set
    //
    TEST(TagQuery, AnyOpWithEveryCategorySet)
    {
        TagQuery query;
        query.m_queryOp = TagQueryOp::Any;
        query.m_hasAnyTags = TAG_A;                   // Passes with A
        query.m_hasAllTags = TAG_B | TAG_C;           // Passes with B and C
        query.m_doesNotHaveAnyTags = TAG_A | TAG_D;   // Passes without A and D
        query.m_doesNotHaveAllTags = TAG_C | TAG_D;   // Passes unless both C and D

        EXPECT_TRUE(query.Resolve(0));                         // doesNotHaveAny, doesNotHaveAll
        EXPECT_TRUE(query.Resolve(TAG_A | TAG_C | TAG_D));     // hasAny
        EXPECT_TRUE(query.Resolve(TAG_B | TAG_C | TAG_D));     // hasAll
        EXPECT_FALSE(query.Resolve(TAG_C | TAG_D));            // Every category fails
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: Under TagQueryOp::Any, unset categories don't count as passing
    //
    TEST(TagQuery, AnyOpIgnoresUnsetCategories)
    {
        TagQuery query;
        query.m_queryOp = TagQueryOp::Any;
        query.m_hasAnyTags = TAG_A;

        EXPECT_FALSE(query.Resolve(0));
        EXPECT_FALSE(query.Resolve(TAG_B));
        EXPECT_TRUE(query.Resolve(TAG_A));

        query.m_hasAllTags = TAG_B | TAG_C;
        EXPECT_FALSE(query.Resolve(TAG_B));         // Only half of hasAll
        EXPECT_TRUE(query.Resolve(TAG_B | TAG_C));  // hasAll
        EXPECT_TRUE(query.Resolve(TAG_A));          // hasAny
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: With only one category set, Any and All give the same result
    //
    TEST(TagQuery, AnyAndAllAgreeWithOneCategory)
    {
        uint8_t const categoryTags = TAG_A | TAG_B;
        for (int category = 0; category < 4; ++category)
        {
            TagQuery anyQuery;
            anyQuery.m_queryOp = TagQueryOp::Any;
            uint8_t* anyCategories[4] = { &anyQuery.m_hasAnyTags, &anyQuery.m_doesNotHaveAnyTags, &anyQuery.m_hasAllTags, &anyQuery.m_doesNotHaveAllTags };
            *anyCategories[category] = categoryTags;

            TagQuery allQuery = anyQuery;
            allQuery.m_queryOp = TagQueryOp::All;

            for (int tags = 0; tags <= 0xFF; ++tags)
            {
                uint8_t t = static_cast<uint8_t>(tags);
                EXPECT_EQ(anyQuery.Resolve(t), allQuery.Resolve(t)) << "category = " << category << ", tags = " << tags;
            }
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: An Any query with nothing set has no requirements, like an empty All query
    //
    TEST(TagQuery, EmptyAnyQueryMatchesEverything)
    {
        TagQuery query;
        query.m_queryOp = TagQueryOp::Any;
        for (int tags = 0; tags <= 0xFF; ++tags)
        {
            EXPECT_TRUE(query.Resolve(static_cast<uint8_t>(tags))) << "tags = " << tags;
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: Daley's walkable-tile query (has IsPath or IsGoal, and not Solid), as the flow field uses it
    //
    TEST(TagQuery, WalkableTileQuery)
    {
        TagQuery walkable;
        walkable.m_hasAnyTags = TILE_PATH | TILE_GOAL;
        walkable.m_doesNotHaveAnyTags = TILE_SOLID;

        EXPECT_FALSE(walkable.Resolve(0));                                  // Plain ground
        EXPECT_TRUE(walkable.Resolve(TILE_PATH));
        EXPECT_TRUE(walkable.Resolve(TILE_GOAL));
        EXPECT_TRUE(walkable.Resolve(TILE_PATH | TILE_VISIBLE | TILE_BLOCKS_TOWERS));
        EXPECT_FALSE(walkable.Resolve(TILE_PATH | TILE_SOLID));             // Tower on the path
        EXPECT_FALSE(walkable.Resolve(TILE_GOAL | TILE_SOLID));
        EXPECT_FALSE(walkable.Resolve(TILE_SOLID | TILE_VISIBLE));          // Wall
    }



    //------------------------------------------------------------------------------------------------------------------
    // Every field has a different value, so swapping any two would be caught
    //
    TEST(TagQuery, SerializeRoundTrip)
    {
        TagQuery original;
        original.m_queryOp = TagQueryOp::Any;
        original.m_hasAnyTags = TAG_A;
        original.m_doesNotHaveAnyTags = TAG_B;
        original.m_hasAllTags = TAG_C;
        original.m_doesNotHaveAllTags = TAG_D;
        BinaryArchive writer;
        writer.Serialize(original);

        TagQuery loaded;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(loaded);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();
        EXPECT_EQ(loaded.m_queryOp, TagQueryOp::Any);
        EXPECT_EQ(loaded.m_hasAnyTags, TAG_A);
        EXPECT_EQ(loaded.m_doesNotHaveAnyTags, TAG_B);
        EXPECT_EQ(loaded.m_hasAllTags, TAG_C);
        EXPECT_EQ(loaded.m_doesNotHaveAllTags, TAG_D);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(TagQuery, SerializedQueryResolvesTheSame)
    {
        TagQuery original;
        original.m_hasAnyTags = TILE_PATH | TILE_GOAL;
        original.m_doesNotHaveAnyTags = TILE_SOLID;
        BinaryArchive writer;
        writer.Serialize(original);

        TagQuery loaded;
        loaded.m_queryOp = TagQueryOp::Any;
        loaded.m_hasAllTags = 0xFF;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(loaded);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();
        for (int tags = 0; tags <= 0xFF; ++tags)
        {
            EXPECT_EQ(loaded.Resolve(static_cast<uint8_t>(tags)), original.Resolve(static_cast<uint8_t>(tags))) << "tags = " << tags;
        }
    }
}
