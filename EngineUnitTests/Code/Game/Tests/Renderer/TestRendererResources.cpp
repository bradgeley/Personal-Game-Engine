// Bradley Christensen - 2022-2026
#include "pch.h"
#include "FakeVertexBuffer.h"
#include "Engine/Renderer/Shader.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>



//----------------------------------------------------------------------------------------------------------------------
// Renderer resource Unit Tests: GPU/vertex/instance buffers (CPU side, via the fakes) and ShaderConfig XML loading
//
namespace TestRendererResources
{
    using TestRenderer::FakeGPUBuffer;
    using TestRenderer::FakeInstanceBuffer;
    using TestRenderer::FakeVertexBuffer;



    //------------------------------------------------------------------------------------------------------------------
    TEST(GPUBufferTests, DirtyTracking)
    {
        GpuBufferConfig config;
        config.m_bufferType = BufferType::VertexBuffer;
        FakeGPUBuffer buffer(config);
        EXPECT_TRUE(buffer.IsDirty()); // new buffers start dirty

        buffer.UpdateGPUBuffer();
        EXPECT_FALSE(buffer.IsDirty());

        int value = 7;
        buffer.AddToCPUBuffer(&value, sizeof(value));
        EXPECT_TRUE(buffer.IsDirty());
        EXPECT_EQ(buffer.GetCPUBufferSize(), sizeof(int));

        buffer.UpdateGPUBuffer();
        buffer.Resize(sizeof(int)); // same size: nothing changed
        EXPECT_FALSE(buffer.IsDirty());
        buffer.Resize(2 * sizeof(int));
        EXPECT_TRUE(buffer.IsDirty());

        buffer.UpdateGPUBuffer();
        buffer.ClearCPUBuffer();
        EXPECT_TRUE(buffer.IsDirty());
        EXPECT_EQ(buffer.GetCPUBufferSize(), 0u);

        buffer.UpdateGPUBuffer();
        buffer.ClearCPUBuffer(); // already empty: nothing changed
        EXPECT_FALSE(buffer.IsDirty());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(GPUBufferTests, AddToCPUBufferAppends)
    {
        GpuBufferConfig config;
        FakeGPUBuffer buffer(config);
        for (int i = 0; i < 100; ++i)
        {
            buffer.AddToCPUBuffer(&i, sizeof(i));
        }

        ASSERT_EQ(buffer.GetCPUBufferSize(), 100 * sizeof(int));
        int const* values = reinterpret_cast<int const*>(static_cast<GPUBuffer const&>(buffer).GetCPUBufferData());
        for (int i = 0; i < 100; ++i)
        {
            EXPECT_EQ(values[i], i);
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(GPUBufferTests, UpdateCPUBufferOverwritesFromStart)
    {
        GpuBufferConfig config;
        FakeGPUBuffer buffer(config);
        int first[2] = { 1, 2 };
        buffer.UpdateCPUBuffer(first, sizeof(first));
        int second = 9;
        buffer.UpdateCPUBuffer(&second, sizeof(second));

        ASSERT_EQ(buffer.GetCPUBufferSize(), sizeof(first)); // never shrinks
        int const* values = reinterpret_cast<int const*>(static_cast<GPUBuffer const&>(buffer).GetCPUBufferData());
        EXPECT_EQ(values[0], 9);
        EXPECT_EQ(values[1], 2);
    }



    //------------------------------------------------------------------------------------------------------------------
    // Reading a vert through a const buffer used to call the non-const GetCPUBufferData, which marks the buffer dirty
    // and forces a GPU re-upload for no reason
    //
    TEST(VertexBufferTests, ConstReadDoesNotMarkDirty)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>();
        verts.AddVert(Vertex_PCU(Vec2(1.f, 2.f)));
        verts.UpdateGPUBuffer();
        ASSERT_FALSE(verts.IsDirty());

        VertexBuffer const& constVerts = verts;
        EXPECT_FLOAT_EQ(constVerts.GetVert<Vertex_PCU>(0).pos.y, 2.f);
        EXPECT_FALSE(verts.IsDirty());

        // Non-const access hands out a writable reference, so it does mark dirty
        verts.GetVert<Vertex_PCU>(0).pos.y = 3.f;
        EXPECT_TRUE(verts.IsDirty());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(VertexBufferTests, ResizeClearAndCounts)
    {
        FakeVertexBuffer verts;
        verts.Initialize<Vertex_PCU>(16);
        EXPECT_TRUE(verts.IsEmpty());
        EXPECT_EQ(verts.GetStride(), (int) sizeof(Vertex_PCU));
        EXPECT_TRUE(verts.MatchesVertType<Vertex_PCU>());
        EXPECT_FALSE(verts.MatchesVertType<int>());

        verts.Resize(5);
        EXPECT_EQ(verts.GetNumVerts(), 5);

        std::vector<Vertex_PCU> more(3, Vertex_PCU(Vec2(1.f, 1.f)));
        verts.AddVerts(more);
        EXPECT_EQ(verts.GetNumVerts(), 8);

        verts.ClearVerts();
        EXPECT_TRUE(verts.IsEmpty());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(InstanceBufferTests, ConstReadDoesNotMarkDirty)
    {
        FakeInstanceBuffer instances;
        instances.Initialize<int>();
        instances.AddInstance(5);
        instances.AddInstance(6);
        instances.UpdateGPUBuffer();
        ASSERT_FALSE(instances.IsDirty());
        ASSERT_EQ(instances.GetNumInstances(), 2);

        InstanceBuffer const& constInstances = instances;
        EXPECT_EQ(constInstances.GetInstance<int>(1), 6);
        EXPECT_FALSE(instances.IsDirty());
    }



    //------------------------------------------------------------------------------------------------------------------
    // ShaderConfig::MakeFromXML
    //
    class ShaderConfigTest : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            m_dir = std::filesystem::temp_directory_path() / "EngineUnitTests_ShaderConfig";
            std::filesystem::create_directories(m_dir);
        }

        void TearDown() override
        {
            std::error_code ec;
            std::filesystem::remove_all(m_dir, ec);
        }

        std::string WriteXml(char const* fileName, char const* contents)
        {
            std::filesystem::path path = m_dir / fileName;
            std::ofstream file(path);
            file << contents;
            return path.string();
        }

        std::filesystem::path m_dir;
    };



    //------------------------------------------------------------------------------------------------------------------
    TEST_F(ShaderConfigTest, ReadsAttributesAndLayout)
    {
        std::string path = WriteXml("Full.xml",
            "<Shader name=\"TestShader\" source=\"Data/Shaders/Test.hlsl\" vertex=\"MyVertex\" pixel=\"MyPixel\">\n"
            "  <InputLayout>\n"
            "    <InputLayoutAttribute semantic=\"POSITION\" format=\"Float3\" inputSlot=\"0\"/>\n"
            "    <InputLayoutAttribute semantic=\"TINT\" format=\"Rgba8\" inputSlot=\"0\"/>\n"
            "    <InputLayoutAttribute semantic=\"UVS\" format=\"Float2\" inputSlot=\"0\"/>\n"
            "    <InputLayoutAttribute semantic=\"OFFSET\" format=\"Float2\" inputSlot=\"1\" isPerInstance=\"true\"/>\n"
            "    <InputLayoutAttribute semantic=\"SCALE\" format=\"Float1\" inputSlot=\"1\" isPerInstance=\"true\"/>\n"
            "  </InputLayout>\n"
            "</Shader>\n");

        ShaderConfig config = ShaderConfig::MakeFromXML(path.c_str());
        EXPECT_EQ(config.m_name, Name("TestShader"));
        EXPECT_EQ(config.m_sourceFilePath, "Data/Shaders/Test.hlsl");
        EXPECT_EQ(config.m_vertexEntry, "MyVertex");
        EXPECT_EQ(config.m_pixelEntry, "MyPixel");

        std::vector<InputLayoutAttribute> const& attributes = config.m_inputLayout.m_attributes;
        ASSERT_EQ(attributes.size(), 5u);

        // Byte offsets accumulate per input slot
        EXPECT_EQ(attributes[0].m_alignedByteOffset, 0u);
        EXPECT_EQ(attributes[1].m_alignedByteOffset, 12u);
        EXPECT_EQ(attributes[2].m_alignedByteOffset, 16u);
        EXPECT_EQ(attributes[3].m_alignedByteOffset, 0u);
        EXPECT_EQ(attributes[4].m_alignedByteOffset, 8u);

        EXPECT_EQ(attributes[1].m_format, InputLayoutAttributeFormat::Rgba8);
        EXPECT_FALSE(attributes[0].m_isPerInstance);
        EXPECT_TRUE(attributes[3].m_isPerInstance);
        EXPECT_EQ(attributes[4].m_inputSlot, 1u);
    }



    //------------------------------------------------------------------------------------------------------------------
    // Missing vertex/pixel attributes used to become empty entry point names (which fail to compile) instead of keeping
    // the VertexMain/PixelMain defaults
    //
    TEST_F(ShaderConfigTest, MissingEntryPointsKeepDefaults)
    {
        std::string path = WriteXml("NoEntries.xml", "<Shader name=\"TestShader\" source=\"Test.hlsl\"/>\n");

        ShaderConfig config = ShaderConfig::MakeFromXML(path.c_str());
        EXPECT_EQ(config.m_vertexEntry, "VertexMain");
        EXPECT_EQ(config.m_pixelEntry, "PixelMain");
        EXPECT_TRUE(config.m_inputLayout.m_attributes.empty());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(InputLayoutTests, FormatFromStringAndSizes)
    {
        EXPECT_EQ(InputLayout::GetInputLayoutAttributeFormatFromString("float3"), InputLayoutAttributeFormat::Float3);
        EXPECT_EQ(InputLayout::GetInputLayoutAttributeFormatFromString("RGBA8"), InputLayoutAttributeFormat::Rgba8);
        EXPECT_EQ(InputLayout::GetInputLayoutAttributeFormatFromString("R8G8B8A8_UINT"), InputLayoutAttributeFormat::R8G8B8A8_UINT);

        EXPECT_EQ(InputLayout::GetNumBytesForFormat(InputLayoutAttributeFormat::Float3), 12);
        EXPECT_EQ(InputLayout::GetNumBytesForFormat(InputLayoutAttributeFormat::Rgba8), 4);
        EXPECT_EQ(InputLayout::GetNumBytesForFormat(InputLayoutAttributeFormat::Uint4), 16);
        EXPECT_EQ(InputLayout::GetNumBytesForFormat(InputLayoutAttributeFormat::R8_UNORM), 1);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(InputLayoutTests, CombineAssignsSlotsPerLayout)
    {
        InputLayout combined = InputLayout::Combine(*Vertex_PCU::GetInputLayout(), *Vertex_PCU::GetInputLayout());
        ASSERT_EQ(combined.m_attributes.size(), 6u);
        for (int i = 0; i < 3; ++i)
        {
            EXPECT_EQ(combined.m_attributes[i].m_inputSlot, 0u);
            EXPECT_EQ(combined.m_attributes[i + 3].m_inputSlot, 1u);
            EXPECT_EQ(combined.m_attributes[i].m_alignedByteOffset, combined.m_attributes[i + 3].m_alignedByteOffset);
        }
    }
}
