// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/Math/FastGrid.h"
#include "Engine/Math/IntVec2.h"
#include <gtest/gtest.h>



//----------------------------------------------------------------------------------------------------------------------
// FastGrid Unit Tests
//
namespace TestFastGrid
{
    // 4x4: rows are 4 wide, so index = y * 4 + x
    using Grid4x4 = FastGrid<int, 2>;



    //------------------------------------------------------------------------------------------------------------------
    // Test: x and y come straight from the index bits, and round trip with GetIndexForCoords
    //
    TEST(FastGrid, XAndYForIndex)
    {
        Grid4x4 grid(0);
        for (int index = 0; index < 16; ++index)
        {
            int x = Grid4x4::GetXForIndex(index);
            int y = Grid4x4::GetYForIndex(index);
            EXPECT_EQ(x, index % 4) << "index = " << index;
            EXPECT_EQ(y, index / 4) << "index = " << index;
            EXPECT_EQ(grid.GetCoordsForIndex(index), IntVec2(x, y)) << "index = " << index;
            EXPECT_EQ(grid.GetIndexForCoords(x, y), index) << "index = " << index;
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: An interior cell has all four neighbors, one step away in index
    //
    TEST(FastGrid, NeighborsOfInteriorCell)
    {
        Grid4x4 grid(0);
        int const index = grid.GetIndexForCoords(1, 2);
        int neighbor = -1;

        EXPECT_TRUE(grid.GetIndexNorthOf(index, neighbor));
        EXPECT_EQ(neighbor, grid.GetIndexForCoords(1, 3));
        EXPECT_TRUE(grid.GetIndexSouthOf(index, neighbor));
        EXPECT_EQ(neighbor, grid.GetIndexForCoords(1, 1));
        EXPECT_TRUE(grid.GetIndexEastOf(index, neighbor));
        EXPECT_EQ(neighbor, grid.GetIndexForCoords(2, 2));
        EXPECT_TRUE(grid.GetIndexWestOf(index, neighbor));
        EXPECT_EQ(neighbor, grid.GetIndexForCoords(0, 2));
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: Every edge is respected, and a failed lookup leaves the out value alone
    //
    TEST(FastGrid, NeighborsAtEdges)
    {
        Grid4x4 grid(0);
        int neighbor = -1;

        // Bottom-left corner: no south or west
        EXPECT_FALSE(grid.GetIndexSouthOf(grid.GetIndexForCoords(0, 0), neighbor));
        EXPECT_FALSE(grid.GetIndexWestOf(grid.GetIndexForCoords(0, 0), neighbor));
        EXPECT_EQ(neighbor, -1);

        // Top-right corner: no north or east
        EXPECT_FALSE(grid.GetIndexNorthOf(grid.GetIndexForCoords(3, 3), neighbor));
        EXPECT_FALSE(grid.GetIndexEastOf(grid.GetIndexForCoords(3, 3), neighbor));
        EXPECT_EQ(neighbor, -1);

        // East edge of a middle row: index + 1 would wrap onto the next row, so it must fail
        EXPECT_FALSE(grid.GetIndexEastOf(grid.GetIndexForCoords(3, 1), neighbor));
        // West edge of a middle row: index - 1 would wrap onto the row below
        EXPECT_FALSE(grid.GetIndexWestOf(grid.GetIndexForCoords(0, 2), neighbor));
        EXPECT_EQ(neighbor, -1);
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: Neighbor lookups agree with IsValidCoords on every cell of the grid
    //
    TEST(FastGrid, NeighborsMatchCoordsBoundsCheck)
    {
        Grid4x4 grid(0);
        for (int index = 0; index < 16; ++index)
        {
            IntVec2 coords = grid.GetCoordsForIndex(index);
            int neighbor = -1;

            bool hasNorth = grid.GetIndexNorthOf(index, neighbor);
            EXPECT_EQ(hasNorth, grid.IsValidCoords(coords + IntVec2(0, 1))) << "index = " << index;
            bool hasSouth = grid.GetIndexSouthOf(index, neighbor);
            EXPECT_EQ(hasSouth, grid.IsValidCoords(coords + IntVec2(0, -1))) << "index = " << index;
            bool hasEast = grid.GetIndexEastOf(index, neighbor);
            EXPECT_EQ(hasEast, grid.IsValidCoords(coords + IntVec2(1, 0))) << "index = " << index;
            bool hasWest = grid.GetIndexWestOf(index, neighbor);
            EXPECT_EQ(hasWest, grid.IsValidCoords(coords + IntVec2(-1, 0))) << "index = " << index;
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    // Test: The neighbor helpers are static, since a FastGrid is always 2^Pow2 by 2^Pow2
    //
    TEST(FastGrid, NeighborsWithoutAnInstance)
    {
        int neighbor = -1;
        EXPECT_TRUE(Grid4x4::GetIndexNorthOf(12 - 4, neighbor)); // (0, 2) -> (0, 3)
        EXPECT_EQ(neighbor, 12);
        EXPECT_FALSE(Grid4x4::GetIndexNorthOf(12, neighbor));   // (0, 3) is the top row
        EXPECT_TRUE(Grid4x4::GetIndexSouthOf(4, neighbor));     // (0, 1) -> (0, 0)
        EXPECT_EQ(neighbor, 0);
        EXPECT_TRUE(Grid4x4::GetIndexEastOf(0, neighbor));      // (0, 0) -> (1, 0)
        EXPECT_EQ(neighbor, 1);
        EXPECT_TRUE(Grid4x4::GetIndexWestOf(1, neighbor));      // (1, 0) -> (0, 0)
        EXPECT_EQ(neighbor, 0);
    }
}
