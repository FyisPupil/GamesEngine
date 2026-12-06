#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "GamesEngine/Core/FileSystem.h"

namespace
{
    namespace fs = std::filesystem;

    class FileSystemTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            // 用可执行文件所在目录下的临时目录，避免依赖 TEMP 环境变量
            m_Dir = ge::FileSystem::GetExecutableDir() / "test_output" / "filesystem";
            std::error_code ec;
            fs::remove_all(m_Dir, ec); // 每个用例从干净目录开始
            ASSERT_TRUE(ge::FileSystem::CreateDirectories(m_Dir));
        }

        void TearDown() override
        {
            std::error_code ec;
            fs::remove_all(m_Dir, ec);
        }

        fs::path m_Dir;
    };
}

TEST_F(FileSystemTests, WriteThenReadTextRoundTrip)
{
    const fs::path file = m_Dir / "hello.txt";
    const std::string content = "GamesEngine\n第二行 UTF-8：引擎\n";

    EXPECT_TRUE(ge::FileSystem::WriteTextFile(file, content));
    EXPECT_TRUE(ge::FileSystem::Exists(file));
    EXPECT_TRUE(ge::FileSystem::IsRegularFile(file));
    EXPECT_FALSE(ge::FileSystem::IsDirectory(file));

    std::string read;
    EXPECT_TRUE(ge::FileSystem::ReadTextFile(file, read));
    EXPECT_EQ(read, content);
    EXPECT_EQ(ge::FileSystem::GetFileSize(file), content.size());
}

TEST_F(FileSystemTests, ReadMissingFileReturnsFalse)
{
    std::string out = "unchanged";
    EXPECT_FALSE(ge::FileSystem::ReadTextFile(m_Dir / "nope.txt", out));
    EXPECT_EQ(out, "unchanged");

    EXPECT_TRUE(ge::FileSystem::ReadTextFile(m_Dir / "nope.txt").empty());
}

TEST_F(FileSystemTests, WriteCreatesParentDirectories)
{
    const fs::path deep = m_Dir / "a" / "b" / "c.txt";
    EXPECT_FALSE(ge::FileSystem::Exists(deep));
    EXPECT_TRUE(ge::FileSystem::WriteTextFile(deep, "deep"));
    EXPECT_TRUE(ge::FileSystem::Exists(deep));
    EXPECT_EQ(ge::FileSystem::ReadTextFile(deep), "deep");
}

TEST_F(FileSystemTests, ExtensionAndNameHelpers)
{
    const fs::path p = m_Dir / "Sprite.PNG";
    EXPECT_EQ(ge::FileSystem::GetFileName(p), "Sprite.PNG");
    EXPECT_EQ(ge::FileSystem::GetFileNameWithoutExtension(p), "Sprite");
    EXPECT_EQ(ge::FileSystem::GetExtension(p), "png"); // 小写、不带点

    EXPECT_TRUE(ge::FileSystem::GetExtension(m_Dir / "noext").empty());
}

TEST_F(FileSystemTests, ListFilesFiltersAndSorts)
{
    EXPECT_TRUE(ge::FileSystem::WriteTextFile(m_Dir / "b.vert", "v"));
    EXPECT_TRUE(ge::FileSystem::WriteTextFile(m_Dir / "a.vert", "v"));
    EXPECT_TRUE(ge::FileSystem::WriteTextFile(m_Dir / "c.frag", "f"));

    const auto verts = ge::FileSystem::ListFiles(m_Dir, "vert");
    ASSERT_EQ(verts.size(), 2u);
    EXPECT_EQ(ge::FileSystem::GetFileName(verts[0]), "a.vert");
    EXPECT_EQ(ge::FileSystem::GetFileName(verts[1]), "b.vert");

    const auto all = ge::FileSystem::ListFiles(m_Dir);
    EXPECT_EQ(all.size(), 3u);
}

TEST_F(FileSystemTests, BinaryRoundTrip)
{
    const fs::path file = m_Dir / "blob.bin";
    const std::vector<std::uint8_t> data = {0x00, 0x01, 0x7F, 0xFF, 0x10};

    EXPECT_TRUE(ge::FileSystem::WriteBinaryFile(file, data.data(), data.size()));

    std::vector<std::uint8_t> read;
    EXPECT_TRUE(ge::FileSystem::ReadBinaryFile(file, read));
    EXPECT_EQ(read, data);
}

TEST(FileSystemProcessTests, ExecutableDirIsAbsoluteAndExists)
{
    const fs::path dir = ge::FileSystem::GetExecutableDir();
    EXPECT_FALSE(dir.empty());
    EXPECT_TRUE(dir.is_absolute());
    EXPECT_TRUE(ge::FileSystem::IsDirectory(dir));
    EXPECT_FALSE(ge::FileSystem::GetWorkingDir().empty());
}
