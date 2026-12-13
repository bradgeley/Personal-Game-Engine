// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/Core/FileUtils.h"
#include <gtest/gtest.h>
#include <filesystem>
#include <string>



//----------------------------------------------------------------------------------------------------------------------
// FileUtils Tests
//
// Writes into a scratch folder under the system temp directory, removed after each test
//
namespace TestFileUtils
{
    namespace fs = std::filesystem;



    //----------------------------------------------------------------------------------------------------------------------
    class FileUtilsTest : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            m_root = fs::temp_directory_path() / "EngineUnitTests_FileUtils";
            std::error_code error;
            fs::remove_all(m_root, error);
            fs::create_directories(m_root, error);
            ASSERT_FALSE(error) << error.message();
        }

        void TearDown() override
        {
            std::error_code error;
            fs::remove_all(m_root, error);
        }

        std::string PathFor(std::string const& relative) const
        {
            return (m_root / relative).generic_string();
        }

        fs::path m_root;
    };



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(FileUtilsTest, WriteWithExtension_MakesParentDirsAndWritesFile)
    {
        std::string path = PathFor("a/b/c/file.txt");
        EXPECT_EQ(FileUtils::FileWriteFromString(path, "hello"), 5);
        EXPECT_TRUE(fs::is_directory(m_root / "a/b/c"));
        EXPECT_TRUE(fs::is_regular_file(path));

        std::string readBack;
        EXPECT_EQ(FileUtils::FileReadToString(path, readBack), 5);
        EXPECT_EQ(readBack, "hello");
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(FileUtilsTest, WriteWithoutExtension_FileIsNotMadeIntoADirectory)
    {
        // Previously the file name itself was created as a directory, so the write failed
        std::string path = PathFor("saves/save");
        EXPECT_EQ(FileUtils::FileWriteFromString(path, "data"), 4);
        EXPECT_TRUE(fs::is_regular_file(path));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(FileUtilsTest, WriteWithDotsInDirectoryNames)
    {
        // Previously the path was split on every '.', creating the wrong directories
        std::string path = PathFor("v1.2/data.backup/file.txt");
        EXPECT_EQ(FileUtils::FileWriteFromString(path, "x"), 1);
        EXPECT_TRUE(fs::is_directory(m_root / "v1.2/data.backup"));
        EXPECT_TRUE(fs::is_regular_file(path));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(FileUtilsTest, WriteWithBackslashes)
    {
        std::string path = (m_root / "win").string() + "\\style\\file.txt";
        EXPECT_EQ(FileUtils::FileWriteFromString(path, "x"), 1);
        EXPECT_TRUE(fs::is_regular_file(path));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(FileUtilsTest, MakeDirs_ExistingDirsAndBareFileName_DoNothing)
    {
        EXPECT_TRUE(FileUtils::FileMakeDirsInPath(PathFor("x/y/file.txt")));
        EXPECT_FALSE(FileUtils::FileMakeDirsInPath(PathFor("x/y/file.txt"))) << "Nothing new to make the second time";
        EXPECT_FALSE(FileUtils::FileMakeDirsInPath("file.txt")) << "No directory part, nothing to make";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(FileUtilsTest, Replace_WritesNewFileThenReplacesIt)
    {
        std::string path = PathFor("saves/settings.xml");
        std::string const first = "first, which is longer";
        std::string const second = "second";
        std::string readBack;

        EXPECT_TRUE(FileUtils::FileReplace(path, reinterpret_cast<uint8_t const*>(first.data()), first.size()));
        FileUtils::FileReadToString(path, readBack);
        EXPECT_EQ(readBack, first);

        EXPECT_TRUE(FileUtils::FileReplace(path, reinterpret_cast<uint8_t const*>(second.data()), second.size()));
        FileUtils::FileReadToString(path, readBack);
        EXPECT_EQ(readBack, second);
        EXPECT_FALSE(fs::exists(path + ".tmp"));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(FileUtilsTest, Replace_FailureLeavesExistingFileAlone)
    {
        std::string path = PathFor("save.dat");
        std::string const data = "new";
        FileUtils::FileWriteFromString(path, "old");
        fs::create_directories(path + ".tmp"); // So the temp file can't be opened

        EXPECT_FALSE(FileUtils::FileReplace(path, reinterpret_cast<uint8_t const*>(data.data()), data.size()));

        std::string readBack;
        FileUtils::FileReadToString(path, readBack);
        EXPECT_EQ(readBack, "old");
    }
}
