// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Math/Vec3.h"
#include "Engine/Renderer/EngineConstantBuffers.h"
#include "Engine/Renderer/Rgba8.h"
#include <gtest/gtest.h>



//----------------------------------------------------------------------------------------------------------------------
// Rgba8 and engine constant buffer Unit Tests
//
namespace TestRgba8
{
    //------------------------------------------------------------------------------------------------------------------
    TEST(Rgba8Tests, Lerp)
    {
        Rgba8 start(0, 100, 200, 0);
        Rgba8 end(255, 200, 0, 255);
        EXPECT_EQ(Rgba8::Lerp(start, end, 0.f), start);
        EXPECT_EQ(Rgba8::Lerp(start, end, 1.f), end);
        EXPECT_EQ(Rgba8::Lerp(start, end, 0.5f), Rgba8(127, 150, 100, 127)); // truncates
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(Rgba8Tests, ScaleClampsAndKeepsAlpha)
    {
        Rgba8 color(200, 100, 50, 77);
        EXPECT_EQ(color * 2.f, Rgba8(255, 200, 100, 77));
        EXPECT_EQ(color * 0.5f, Rgba8(100, 50, 25, 77));
        EXPECT_EQ(color * -1.f, Rgba8(0, 0, 0, 77));
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(Rgba8Tests, BlendTwo)
    {
        EXPECT_EQ(Rgba8::Blend(Rgba8(10, 20, 30, 40), Rgba8(20, 40, 60, 80)), Rgba8(15, 30, 45, 60));
        EXPECT_EQ(Rgba8::Blend(Rgba8(1, 1, 1, 1), Rgba8(2, 2, 2, 2)), Rgba8(1, 1, 1, 1)); // truncates
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(Rgba8Tests, BlendArray)
    {
        Rgba8 colors[3] = { Rgba8(0, 30, 60, 90), Rgba8(30, 60, 90, 120), Rgba8(60, 90, 120, 150) };
        EXPECT_EQ(Rgba8::Blend(colors, 3), Rgba8(30, 60, 90, 120));
        EXPECT_EQ(Rgba8::Blend(colors, 1), colors[0]);
    }



    //------------------------------------------------------------------------------------------------------------------
    // Shaders read the packed color as R in the lowest byte (DXGI R8G8B8A8)
    //
    TEST(Rgba8Tests, GetAsUint32ByteOrder)
    {
        EXPECT_EQ(Rgba8(0x11, 0x22, 0x33, 0x44).GetAsUint32(), 0x44332211u);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(Rgba8Tests, GetAsFloats)
    {
        float floats[4];
        Rgba8(255, 0, 51, 255).GetAsFloats(floats);
        EXPECT_FLOAT_EQ(floats[0], 1.f);
        EXPECT_FLOAT_EQ(floats[1], 0.f);
        EXPECT_FLOAT_EQ(floats[2], 0.2f);
        EXPECT_FLOAT_EQ(floats[3], 1.f);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(Rgba8Tests, Equality)
    {
        EXPECT_TRUE(Rgba8(1, 2, 3, 4) == Rgba8(1, 2, 3, 4));
        EXPECT_FALSE(Rgba8(1, 2, 3, 4) != Rgba8(1, 2, 3, 4));
        EXPECT_TRUE(Rgba8(1, 2, 3, 4) != Rgba8(1, 2, 3, 5));
        EXPECT_TRUE(Rgba8(1, 2, 3, 4) != Rgba8(0, 2, 3, 4));
    }



    //------------------------------------------------------------------------------------------------------------------
    // The renderer only re-uploads constants that compare unequal, so every field that's sent to the GPU must be
    // compared, or changing just that field never reaches the shader.
    //
    TEST(ConstantBufferTests, ModelConstants_EveryFieldCompared)
    {
        ModelConstants base;
        EXPECT_FALSE(base != ModelConstants());

        ModelConstants changedMatrix;
        changedMatrix.m_modelMatrix = Mat44::CreateTranslation3D(Vec3(1.f, 2.f, 3.f));
        EXPECT_TRUE(base != changedMatrix);

        for (int i = 0; i < 4; ++i)
        {
            ModelConstants changedTint;
            changedTint.m_modelRgba[i] = 0.5f;
            EXPECT_TRUE(base != changedTint) << "rgba component " << i;
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(ConstantBufferTests, FontConstants_EveryFieldCompared)
    {
        FontConstants base;
        EXPECT_FALSE(base != FontConstants());

        for (int i = 0; i < 4; ++i)
        {
            FontConstants changedTint;
            changedTint.m_outlineTint[i] = 0.5f;
            EXPECT_TRUE(base != changedTint) << "outline tint component " << i;
        }

        FontConstants changedBoldness;
        changedBoldness.m_boldness += 0.1f;
        EXPECT_TRUE(base != changedBoldness);

        FontConstants changedAntiAlias;
        changedAntiAlias.m_antiAliasAmount += 0.1f;
        EXPECT_TRUE(base != changedAntiAlias);

        FontConstants changedOutline;
        changedOutline.m_outlineThickness += 0.1f;
        EXPECT_TRUE(base != changedOutline);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(ConstantBufferTests, FontConstants_ConstructorConvertsTint)
    {
        FontConstants constants(Rgba8(255, 0, 0, 255), 0.4f, 0.3f, 0.2f);
        EXPECT_FLOAT_EQ(constants.m_outlineTint[0], 1.f);
        EXPECT_FLOAT_EQ(constants.m_outlineTint[1], 0.f);
        EXPECT_FLOAT_EQ(constants.m_outlineTint[3], 1.f);
        EXPECT_FLOAT_EQ(constants.m_boldness, 0.4f);
        EXPECT_FLOAT_EQ(constants.m_antiAliasAmount, 0.3f);
        EXPECT_FLOAT_EQ(constants.m_outlineThickness, 0.2f);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(ConstantBufferTests, CameraConstants_EveryFieldCompared)
    {
        CameraConstants base;
        EXPECT_FALSE(base != CameraConstants());

        CameraConstants changedGameToRender;
        changedGameToRender.m_gameToRender.SetIJK(Vec3(0.f, 0.f, 1.f), Vec3(0.f, 1.f, 0.f), Vec3(1.f, 0.f, 0.f));
        EXPECT_TRUE(base != changedGameToRender);

        CameraConstants changedView;
        changedView.m_worldToCamera = Mat44::CreateTranslation3D(Vec3(1.f, 0.f, 0.f));
        EXPECT_TRUE(base != changedView);

        CameraConstants changedProjection;
        changedProjection.m_cameraToClip = Mat44::CreateOrthoProjection(0.f, 2.f, 0.f, 2.f, 0.f, 1.f);
        EXPECT_TRUE(base != changedProjection);
    }
}
