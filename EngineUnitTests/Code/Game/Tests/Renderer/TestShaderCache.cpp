// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Core/FileUtils.h"
#include "Engine/Renderer/Shader.h"
#include "Engine/Renderer/ShaderCache.h"
#include <gtest/gtest.h>
#include <filesystem>



//----------------------------------------------------------------------------------------------------------------------
// ShaderCache Tests
//
namespace TestShaderCache
{
    static constexpr char const* INCLUDE_PATH = "Temp/ShaderCacheTest/Shared.hlsl";
    static constexpr char const* CACHED_PATH = "Temp/ShaderCache/ShaderCacheTest_PixelMain.bin";
    static constexpr char const* CACHED_PATH_DEBUG = "Temp/ShaderCache/ShaderCacheTest_PixelMain_Debug.bin";
    static constexpr char const* SOURCE = "// Test\n  #include \"Shared.hlsl\"\nfloat4 PixelMain() { return GetColor(); }\n";



    //----------------------------------------------------------------------------------------------------------------------
    class ShaderCacheTest : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            m_config.m_sourceFilePath = "Temp/ShaderCacheTest/ShaderCacheTest.hlsl";
            FileUtils::FileWriteFromString(INCLUDE_PATH, "float4 GetColor() { return 1; }\n");
            RemoveFiles();
        }

        void TearDown() override
        {
            RemoveFiles();
        }

        void RemoveFiles()
        {
            std::error_code error;
            std::filesystem::remove(CACHED_PATH, error);
            std::filesystem::remove(CACHED_PATH_DEBUG, error);
        }

        uint64_t MakeKey(std::string const& source = SOURCE, std::string const& compiler = "Compiler 1")
        {
            return ShaderCache::MakeKey(m_config, source, "PixelMain", compiler);
        }

        ShaderConfig m_config;
        std::vector<uint8_t> const m_byteCode = { 1, 2, 3, 0, 255, 7 };
        std::vector<uint8_t> m_loaded;
    };



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(ShaderCacheTest, Load_AfterSave_GivesTheSameByteCode)
    {
        EXPECT_FALSE(ShaderCache::Load(m_config, "PixelMain", MakeKey(), m_loaded)) << "Nothing was saved yet";
        ShaderCache::Save(m_config, "PixelMain", MakeKey(), m_byteCode.data(), m_byteCode.size());
        ASSERT_TRUE(ShaderCache::Load(m_config, "PixelMain", MakeKey(), m_loaded));
        EXPECT_EQ(m_loaded, m_byteCode);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(ShaderCacheTest, MakeKey_ChangesWithSourceIncludeAndCompiler)
    {
        uint64_t const key = MakeKey();
        EXPECT_EQ(MakeKey(), key);
        EXPECT_NE(MakeKey(std::string(SOURCE) + " "), key);
        EXPECT_NE(MakeKey(SOURCE, "Compiler 2"), key);

        FileUtils::FileWriteFromString(INCLUDE_PATH, "float4 GetColor() { return 0; }\n");
        EXPECT_NE(MakeKey(), key) << "A changed include has to compile the shader again";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(ShaderCacheTest, Load_OtherKeyOrDamagedFile_Fails)
    {
        ShaderCache::Save(m_config, "PixelMain", MakeKey(), m_byteCode.data(), m_byteCode.size());
        EXPECT_FALSE(ShaderCache::Load(m_config, "PixelMain", MakeKey() + 1, m_loaded));

        std::string const path = std::filesystem::exists(CACHED_PATH) ? CACHED_PATH : CACHED_PATH_DEBUG;
        std::vector<uint8_t> file;
        FileUtils::FileReadToBuffer(path, file);
        file.pop_back();
        FileUtils::FileWriteFromBuffer(path, file);
        EXPECT_FALSE(ShaderCache::Load(m_config, "PixelMain", MakeKey(), m_loaded));
    }
}
