// Bradley Christensen - 2022-2026
#include "pch.h"
#include "FakeVertexBuffer.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include "Engine/Renderer/VertexUtils.h"
#include <gtest/gtest.h>
#include <cfloat>



//----------------------------------------------------------------------------------------------------------------------
// VertexUtils Unit Tests (CPU-only, via FakeVertexBuffer)
//
namespace TestVertexUtils
{
    using TestRenderer::FakeVertexBuffer;



    //------------------------------------------------------------------------------------------------------------------
    struct VertBounds
    {
        Vec2 posMins = Vec2(FLT_MAX, FLT_MAX);
        Vec2 posMaxs = Vec2(-FLT_MAX, -FLT_MAX);
        Vec2 uvMins = Vec2(FLT_MAX, FLT_MAX);
        Vec2 uvMaxs = Vec2(-FLT_MAX, -FLT_MAX);
    };



    //------------------------------------------------------------------------------------------------------------------
    static VertBounds GetBounds(VertexBuffer const& verts)
    {
        VertBounds bounds;
        for (int i = 0; i < verts.GetNumVerts(); ++i)
        {
            Vertex_PCU const& vert = verts.GetVert<Vertex_PCU>(i);
            bounds.posMins.x = MathUtils::Min(bounds.posMins.x, vert.pos.x);
            bounds.posMins.y = MathUtils::Min(bounds.posMins.y, vert.pos.y);
            bounds.posMaxs.x = MathUtils::Max(bounds.posMaxs.x, vert.pos.x);
            bounds.posMaxs.y = MathUtils::Max(bounds.posMaxs.y, vert.pos.y);
            bounds.uvMins.x = MathUtils::Min(bounds.uvMins.x, vert.uvs.x);
            bounds.uvMins.y = MathUtils::Min(bounds.uvMins.y, vert.uvs.y);
            bounds.uvMaxs.x = MathUtils::Max(bounds.uvMaxs.x, vert.uvs.x);
            bounds.uvMaxs.y = MathUtils::Max(bounds.uvMaxs.y, vert.uvs.y);
        }
        return bounds;
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexUtilsTests, FakeVertexBuffer_AddAndGet)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        EXPECT_TRUE(verts.IsEmpty());

        verts.AddVert(Vertex_PCU(Vec2(1.f, 2.f), Rgba8::Red));
        verts.AddVert(Vertex_PCU(Vec2(3.f, 4.f), Rgba8::Blue));

        ASSERT_EQ(verts.GetNumVerts(), 2);
        EXPECT_FLOAT_EQ(verts.GetVert<Vertex_PCU>(1).pos.x, 3.f);
        EXPECT_EQ(verts.GetVert<Vertex_PCU>(1).tint, Rgba8::Blue);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexUtilsTests, Rect2D_CornersAndUVs)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        AABB2 uvs(0.25f, 0.5f, 0.75f, 1.f);
        VertexUtils::AddVertsForRect2D(verts, Vec2(1.f, 2.f), Vec2(5.f, 4.f), Rgba8::Green, uvs, 0.5f);

        ASSERT_EQ(verts.GetNumVerts(), 6);
        VertBounds bounds = GetBounds(verts);
        EXPECT_FLOAT_EQ(bounds.posMins.x, 1.f);
        EXPECT_FLOAT_EQ(bounds.posMins.y, 2.f);
        EXPECT_FLOAT_EQ(bounds.posMaxs.x, 5.f);
        EXPECT_FLOAT_EQ(bounds.posMaxs.y, 4.f);
        EXPECT_FLOAT_EQ(bounds.uvMins.x, 0.25f);
        EXPECT_FLOAT_EQ(bounds.uvMins.y, 0.5f);
        EXPECT_FLOAT_EQ(bounds.uvMaxs.x, 0.75f);
        EXPECT_FLOAT_EQ(bounds.uvMaxs.y, 1.f);

        // Each corner's UV matches its position: bottom-left vert first
        Vertex_PCU const& first = verts.GetVert<Vertex_PCU>(0);
        EXPECT_FLOAT_EQ(first.pos.x, 1.f);
        EXPECT_FLOAT_EQ(first.pos.y, 2.f);
        EXPECT_FLOAT_EQ(first.pos.z, 0.5f);
        EXPECT_FLOAT_EQ(first.uvs.x, 0.25f);
        EXPECT_FLOAT_EQ(first.uvs.y, 0.5f);
        EXPECT_EQ(first.tint, Rgba8::Green);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexUtilsTests, Line2D_ExtendsByHalfThickness)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        VertexUtils::AddVertsForLine2D(verts, Vec2(0.f, 0.f), Vec2(10.f, 0.f), 2.f);

        ASSERT_EQ(verts.GetNumVerts(), 6);
        VertBounds bounds = GetBounds(verts);
        EXPECT_NEAR(bounds.posMins.x, -1.f, 1e-5f);
        EXPECT_NEAR(bounds.posMaxs.x, 11.f, 1e-5f);
        EXPECT_NEAR(bounds.posMins.y, -1.f, 1e-5f);
        EXPECT_NEAR(bounds.posMaxs.y, 1.f, 1e-5f);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexUtilsTests, WireBox2D_FourLinesWithinOutline)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        VertexUtils::AddVertsForWireBox2D(verts, AABB2(0.f, 0.f, 10.f, 6.f), 1.f);

        ASSERT_EQ(verts.GetNumVerts(), 24);
        VertBounds bounds = GetBounds(verts);
        EXPECT_NEAR(bounds.posMins.x, -0.5f, 1e-5f);
        EXPECT_NEAR(bounds.posMins.y, -0.5f, 1e-5f);
        EXPECT_NEAR(bounds.posMaxs.x, 10.5f, 1e-5f);
        EXPECT_NEAR(bounds.posMaxs.y, 6.5f, 1e-5f);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexUtilsTests, WireGrid_OneLinePerEdge)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        VertexUtils::AddVertsForWireGrid(verts, AABB2(0.f, 0.f, 4.f, 6.f), IntVec2(2, 3), 0.1f);

        // (2 + 1) column lines + (3 + 1) row lines, 6 verts each
        EXPECT_EQ(verts.GetNumVerts(), (3 + 4) * 6);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexUtilsTests, Grid_ColorsAreRowMajor)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        Rgba8 colors[4] = { Rgba8::Red, Rgba8::Green, Rgba8::Blue, Rgba8::Yellow };
        VertexUtils::AddVertsForGrid(verts, AABB2(0.f, 0.f, 2.f, 2.f), colors, IntVec2(2, 2), Rgba8::TransparentBlack);

        // No grid lines with a transparent line tint, just 4 quads
        ASSERT_EQ(verts.GetNumVerts(), 24);
        for (int cell = 0; cell < 4; ++cell)
        {
            Vertex_PCU const& firstVertOfCell = verts.GetVert<Vertex_PCU>(cell * 6);
            EXPECT_EQ(firstVertOfCell.tint, colors[cell]) << "cell " << cell;
            EXPECT_FLOAT_EQ(firstVertOfCell.pos.x, (float) (cell % 2));
            EXPECT_FLOAT_EQ(firstVertOfCell.pos.y, (float) (cell / 2));
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexUtilsTests, Disc2D_PositionsOnRadius)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        VertexUtils::AddVertsForDisc2D(verts, Vec2(5.f, 5.f), 2.f, 16);

        ASSERT_EQ(verts.GetNumVerts(), 16 * 3);
        VertBounds bounds = GetBounds(verts);
        EXPECT_NEAR(bounds.posMins.x, 3.f, 1e-4f);
        EXPECT_NEAR(bounds.posMaxs.x, 7.f, 1e-4f);
        EXPECT_NEAR(bounds.posMins.y, 3.f, 1e-4f);
        EXPECT_NEAR(bounds.posMaxs.y, 7.f, 1e-4f);
    }



    //------------------------------------------------------------------------------------------------------------------
    // The disc's UVs used a fixed 0.5 radius around the UV box's center, so a disc textured from one sprite of a sheet
    // sampled far outside that sprite
    //
    TEST(VertexUtilsTests, Disc2D_UVsStayInsideUVBox)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        AABB2 spriteUVs(0.5f, 0.25f, 0.75f, 0.5f);
        VertexUtils::AddVertsForDisc2D(verts, Vec2::ZeroVector, 1.f, 16, Rgba8::White, spriteUVs);

        VertBounds bounds = GetBounds(verts);
        EXPECT_NEAR(bounds.uvMins.x, 0.5f, 1e-4f);
        EXPECT_NEAR(bounds.uvMaxs.x, 0.75f, 1e-4f);
        EXPECT_NEAR(bounds.uvMins.y, 0.25f, 1e-4f);
        EXPECT_NEAR(bounds.uvMaxs.y, 0.5f, 1e-4f);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexUtilsTests, WireMesh2D_ThreeLinesPerTriangle)
    {
        FakeVertexBuffer triangles;
        triangles.Initialize<Vertex_PCU>();
        VertexUtils::AddVertsForRect2D(triangles, Vec2(0.f, 0.f), Vec2(1.f, 1.f)); // 2 triangles

        FakeVertexBuffer wire;
        wire.Initialize<Vertex_PCU>();
        VertexUtils::AddVertsForWireMesh2D(wire, triangles, 0.1f);

        EXPECT_EQ(wire.GetNumVerts(), 2 * 3 * 6);
    }



    //------------------------------------------------------------------------------------------------------------------
    // A vert count that isn't a multiple of 3 used to read past the end of the buffer (asserting in GetVert)
    //
    TEST(VertexUtilsTests, WireMesh2D_IgnoresTrailingPartialTriangle)
    {
        FakeVertexBuffer triangles;
        triangles.Initialize<Vertex_PCU>();
        VertexUtils::AddVertsForRect2D(triangles, Vec2(0.f, 0.f), Vec2(1.f, 1.f)); // 6 verts
        triangles.AddVert(Vertex_PCU(Vec2(5.f, 5.f)));                               // + 1 stray vert

        FakeVertexBuffer wire;
        wire.Initialize<Vertex_PCU>();
        VertexUtils::AddVertsForWireMesh2D(wire, triangles, 0.1f);

        EXPECT_EQ(wire.GetNumVerts(), 2 * 3 * 6);
    }
}
