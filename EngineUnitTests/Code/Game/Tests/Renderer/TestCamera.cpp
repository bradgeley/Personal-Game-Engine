// Bradley Christensen - 2022-2026
#include "pch.h"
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
}
