#pragma once
// =============================================================================
// FileSystem：路径与文件读写。Core 层只依赖 STL，不依赖任何图形 API。
// 所有路径统一按 UTF-8 传给上层（Windows 内部用宽字符转换）。
// =============================================================================
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ge
{
    class FileSystem
    {
    public:
        // ---- 路径 ----
        static std::filesystem::path GetExecutablePath();
        static std::filesystem::path GetExecutableDir();
        static std::filesystem::path GetWorkingDir();
        // 资源目录：可执行文件同级 Resource/（找不到就回退到工作目录下的 Resource/）
        static std::filesystem::path GetResourceDir();

        // ---- 查询 ----
        static bool Exists(const std::filesystem::path& path);
        static bool IsDirectory(const std::filesystem::path& path);
        static bool IsRegularFile(const std::filesystem::path& path);
        static std::uintmax_t GetFileSize(const std::filesystem::path& path);

        static std::string GetFileName(const std::filesystem::path& path);
        static std::string GetFileNameWithoutExtension(const std::filesystem::path& path);
        // 返回小写、不含点的扩展名；没有扩展名返回空串
        static std::string GetExtension(const std::filesystem::path& path);

        // 列出目录下的文件；extension 为空表示不过滤，否则按小写扩展名匹配（不带点）
        static std::vector<std::filesystem::path> ListFiles(const std::filesystem::path& directory,
                                                           std::string_view extension = {},
                                                           bool recursive = false);

        // ---- 目录 ----
        static bool CreateDirectories(const std::filesystem::path& path);
        static bool RemoveFile(const std::filesystem::path& path);

        // ---- 读写 ----
        static bool ReadTextFile(const std::filesystem::path& path, std::string& out);
        static std::string ReadTextFile(const std::filesystem::path& path);
        static bool WriteTextFile(const std::filesystem::path& path, std::string_view content);

        static bool ReadBinaryFile(const std::filesystem::path& path, std::vector<std::uint8_t>& out);
        static bool WriteBinaryFile(const std::filesystem::path& path, const void* data, std::size_t size);

        // path -> UTF-8 std::string（C++17/C++20 下行为一致）
        static std::string ToUtf8(const std::filesystem::path& path);
    };
}
