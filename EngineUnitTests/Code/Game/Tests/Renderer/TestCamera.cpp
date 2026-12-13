// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Renderer/Camera.h"
#include "Engine/Renderer/RendererSettings.h"
#include <gtest/gtest.h>



//----------------------------------------------------------------------------------------------------------------------
// Camera and RendererSettings Unit Tests
//
namespace TestCamera
{
    //------------------------------------------------------------------------------------------------------------------
    // SetOrthoCenter used to write the new mins into m_maxs, leaving mins unchanged
    //
    TEST(CameraTests, SetOrthoCenterKeepsDimensions)
    {
        Camera camera(Vec3(0.f, 0.f, 0.f), Vec3(10.f, 20.f, 2.f));
        camera.SetOrthoCenter(Vec3(100.f, 200.f, 5.f));

        Vec3 center = camera.GetOrthoCenter();
        Vec3 dims = camera.GetOrthoDimensions();
        EXPECT_FLOAT_EQ(center.x, 100.f);
        EXPECT_FLOAT_EQ(center.y, 200.f);
        EXPECT_FLOAT_EQ(center.z, 5.f);
        EXPECT_FLOAT_EQ(dims.x, 10.f);
        EXPECT_FLOAT_EQ(dims.y, 20.f);
        EXPECT_FLOAT_EQ(dims.z, 2.f);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(CameraTests, SetOrthoCenter2DKeepsDimensionsAndZ)
    {
        Camera camera(Vec3(0.f, 0.f, -1.f), Vec3(10.f, 20.f, 1.f));
        camera.SetOrthoCenter2D(Vec2(-5.f, 5.f));

        AABB2 bounds = camera.GetOrthoBounds2D();
        EXPECT_FLOAT_EQ(bounds.mins.x, -10.f);
        EXPECT_FLOAT_EQ(bounds.mins.y, -5.f);
        EXPECT_FLOAT_EQ(bounds.maxs.x, 0.f);
        EXPECT_FLOAT_EQ(bounds.maxs.y, 15.f);
        EXPECT_FLOAT_EQ(camera.GetOrthoDimensions().z, 2.f);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(CameraTests, ScreenToWorldRoundTrip)
    {
        Camera camera(0.f, 0.f, 16.f, 9.f);
        camera.SetPosition2D(Vec2(100.f, 50.f));

        Vec2 world = camera.ScreenToWorldOrtho(Vec2(0.25f, 0.5f));
        EXPECT_FLOAT_EQ(world.x, 104.f);
        EXPECT_FLOAT_EQ(world.y, 54.5f);

        Vec2 screen = camera.WorldToScreenRelativeOrtho(world);
        EXPECT_FLOAT_EQ(screen.x, 0.25f);
        EXPECT_FLOAT_EQ(screen.y, 0.5f);
    }



    //------------------------------------------------------------------------------------------------------------------
    // Point transform the way the shaders do it: mul(matrix, float4(p, 1)), with I/J/K/T stored as columns
    //
    Vec3 TransformPoint(Mat44 const& m, Vec3 const& p)
    {
        float const* v = m.GetAsFloatArray();
        return Vec3(v[Mat44::Ix] * p.x + v[Mat44::Jx] * p.y + v[Mat44::Kx] * p.z + v[Mat44::Tx],
                    v[Mat44::Iy] * p.x + v[Mat44::Jy] * p.y + v[Mat44::Ky] * p.z + v[Mat44::Ty],
                    v[Mat44::Iz] * p.x + v[Mat44::Jz] * p.y + v[Mat44::Kz] * p.z + v[Mat44::Tz]);
    }



    //------------------------------------------------------------------------------------------------------------------
    // The game-space matrix used to be dropped by GetCameraConstants, so the shaders always got identity
    //
    TEST(CameraTests, GameSpaceReachesCameraConstants)
    {
        // x-forward, y-left, z-up game space
        Camera camera;
        camera.DefineGameSpace(Vec3(1.f, 0.f, 0.f), Vec3(0.f, 1.f, 0.f), Vec3(0.f, 0.f, 1.f));
        Mat44 gameToRender = camera.GetCameraConstants().m_gameToRender;
        EXPECT_FALSE(gameToRender == Mat44::Identity);

        // Game forward/left/up become render +Z (into the screen), -X, and +Y
        Vec3 forward = TransformPoint(gameToRender, Vec3(1.f, 0.f, 0.f));
        Vec3 left = TransformPoint(gameToRender, Vec3(0.f, 1.f, 0.f));
        Vec3 up = TransformPoint(gameToRender, Vec3(0.f, 0.f, 1.f));
        EXPECT_FLOAT_EQ(forward.z, 1.f);
        EXPECT_FLOAT_EQ(forward.x, 0.f);
        EXPECT_FLOAT_EQ(left.x, -1.f);
        EXPECT_FLOAT_EQ(left.z, 0.f);
        EXPECT_FLOAT_EQ(up.y, 1.f);
        EXPECT_FLOAT_EQ(up.z, 0.f);
    }



    //------------------------------------------------------------------------------------------------------------------
    // Daley and GalaxyBrain both use the render axes as their game axes, so their matrix must stay identity
    //
    TEST(CameraTests, RenderAlignedGameSpaceIsIdentity)
    {
        Camera camera;
        camera.DefineGameSpace(Vec3(0.f, 0.f, 1.f), Vec3(-1.f, 0.f, 0.f), Vec3(0.f, 1.f, 0.f));
        EXPECT_TRUE(camera.GetCameraConstants().m_gameToRender == Mat44::Identity);
        EXPECT_TRUE(Camera().GetCameraConstants().m_gameToRender == Mat44::Identity);
    }



    //------------------------------------------------------------------------------------------------------------------
    // "= { InvalidID }" only set slot 0; slots 1-15 were 0, a valid texture ID, so they looked bound to texture 0
    //
    TEST(RendererSettingsTests, AllTextureSlotsStartUnbound)
    {
        RendererSettings settings;
        for (int slot = 0; slot < 16; ++slot)
        {
            EXPECT_EQ(settings.m_boundTextures[slot], RendererUtils::InvalidID) << "slot " << slot;
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    // The D3D11 renderer always tested LessOrEqual and wrote depth; the settings now drive it, so their defaults must match
    // (m_writeDepth used to default to false, which would have turned depth writes off everywhere once wired in)
    //
    TEST(RendererSettingsTests, DepthDefaultsMatchPreviousBehavior)
    {
        RendererSettings settings;
        EXPECT_EQ(settings.m_depthTest, DepthTest::LessOrEqual);
        EXPECT_TRUE(settings.m_writeDepth);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(CameraTests, SerializeKeepsTheView)
    {
        Camera original(Vec3(-1.f, -2.f, -3.f), Vec3(10.f, 20.f, 30.f));
        original.SetPosition(Vec3(4.f, 5.f, 6.f));
        original.SetRotation2D(37.f);
        BinaryArchive writer;
        writer.Serialize(original);

        Camera loaded;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(loaded);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();

        Vec3 position = loaded.GetPosition();
        EXPECT_EQ(position.x, 4.f);
        EXPECT_EQ(position.y, 5.f);
        EXPECT_EQ(position.z, 6.f);
        EXPECT_EQ(loaded.GetRotation2D(), 37.f);
        AABB2 bounds = loaded.GetOrthoBounds2D();
        EXPECT_EQ(bounds.mins.x, -1.f);
        EXPECT_EQ(bounds.mins.y, -2.f);
        EXPECT_EQ(bounds.maxs.x, 10.f);
        EXPECT_EQ(bounds.maxs.y, 20.f);
        EXPECT_TRUE(loaded.CalculateViewMatrix() == original.CalculateViewMatrix());
        EXPECT_TRUE(loaded.CalculateOrthoProjectionMatrix() == original.CalculateOrthoProjectionMatrix()); // Also covers the z bounds
    }



    //------------------------------------------------------------------------------------------------------------------
    // The game space is set up in code, so loading leaves the camera's own alone
    //
    TEST(CameraTests, SerializeLeavesOutTheGameSpace)
    {
        Camera original(0.f, 0.f, 10.f, 10.f);
        BinaryArchive writer;
        writer.Serialize(original);

        Camera loaded;
        loaded.DefineGameSpace(Vec3(1.f, 0.f, 0.f), Vec3(0.f, 1.f, 0.f), Vec3(0.f, 0.f, 1.f));
        Mat44 gameSpaceBefore = loaded.GetCameraConstants().m_gameToRender;
        ASSERT_FALSE(gameSpaceBefore == original.GetCameraConstants().m_gameToRender);

        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(loaded);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();
        EXPECT_TRUE(loaded.GetCameraConstants().m_gameToRender == gameSpaceBefore);
    }
}
