#include "GamesEngine/Core/FileSystem.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace ge
{
    namespace fs = std::filesystem;

    namespace
    {
        std::string ToLower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }
    }

    std::string FileSystem::ToUtf8(const fs::path& path)
    {
#if defined(__cpp_char8_t)
        const std::u8string u8 = path.u8string();
        return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
#else
        return path.u8string();
#endif
    }

    fs::path FileSystem::GetExecutablePath()
    {
#if defined(_WIN32)
        std::wstring buffer;
        buffer.resize(MAX_PATH);

        for (;;)
        {
            const DWORD length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
            if (length == 0)
            {
                return fs::path();
            }
            if (length < buffer.size() - 1)
            {
                buffer.resize(length);
                return fs::path(buffer);
            }
            // 缓冲区不够（路径太长），加倍重试
            buffer.resize(buffer.size() * 2);
        }
#else
        return fs::read_symlink("/proc/self/exe");
#endif
    }

    fs::path FileSystem::GetExecutableDir()
    {
        const fs::path exe = GetExecutablePath();
        return exe.empty() ? fs::current_path() : exe.parent_path();
    }

    fs::path FileSystem::GetWorkingDir()
    {
        std::error_code ec;
        const fs::path cwd = fs::current_path(ec);
        return ec ? fs::path() : cwd;
    }

    fs::path FileSystem::GetResourceDir()
    {
        std::error_code ec;
        fs::path candidate = GetExecutableDir() / "Resource";
        if (fs::exists(candidate, ec))
        {
            return candidate;
        }

        candidate = GetWorkingDir() / "Resource";
        if (fs::exists(candidate, ec))
        {
            return candidate;
        }

        return fs::path();
    }

    bool FileSystem::Exists(const fs::path& path)
    {
        std::error_code ec;
        return fs::exists(path, ec) && !ec;
    }

    bool FileSystem::IsDirectory(const fs::path& path)
    {
        std::error_code ec;
        return fs::is_directory(path, ec) && !ec;
    }

    bool FileSystem::IsRegularFile(const fs::path& path)
    {
        std::error_code ec;
        return fs::is_regular_file(path, ec) && !ec;
    }

    std::uintmax_t FileSystem::GetFileSize(const fs::path& path)
    {
        std::error_code ec;
        const std::uintmax_t size = fs::file_size(path, ec);
        return ec ? 0 : size;
    }

    std::string FileSystem::GetFileName(const fs::path& path)
    {
        return ToUtf8(path.filename());
    }

    std::string FileSystem::GetFileNameWithoutExtension(const fs::path& path)
    {
        return ToUtf8(path.stem());
    }

    std::string FileSystem::GetExtension(const fs::path& path)
    {
        std::string ext = ToUtf8(path.extension());
        if (!ext.empty() && ext.front() == '.')
        {
            ext.erase(ext.begin());
        }
        return ToLower(ext);
    }

    std::vector<fs::path> FileSystem::ListFiles(const fs::path& directory, std::string_view extension, bool recursive)
    {
        std::vector<fs::path> result;
        std::error_code ec;

        if (!fs::is_directory(directory, ec) || ec)
        {
            return result;
        }

        const std::string wanted = ToLower(std::string(extension));

        const auto consider = [&](const fs::directory_entry& entry) {
            if (!entry.is_regular_file(ec) || ec)
            {
                return;
            }
            if (wanted.empty() || GetExtension(entry.path()) == wanted)
            {
                result.push_back(entry.path());
            }
        };

        if (recursive)
        {
            for (const auto& entry : fs::recursive_directory_iterator(directory, ec))
            {
                consider(entry);
            }
        }
        else
        {
            for (const auto& entry : fs::directory_iterator(directory, ec))
            {
                consider(entry);
            }
        }

        std::sort(result.begin(), result.end());
        return result;
    }

    bool FileSystem::CreateDirectories(const fs::path& path)
    {
        std::error_code ec;
        fs::create_directories(path, ec);
        return !ec;
    }

    bool FileSystem::RemoveFile(const fs::path& path)
    {
        std::error_code ec;
        fs::remove(path, ec);
        return !ec;
    }

    bool FileSystem::ReadTextFile(const fs::path& path, std::string& out)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            return false;
        }

        file.seekg(0, std::ios::end);
        const std::streamoff size = file.tellg();
        if (size < 0)
        {
            return false;
        }
        file.seekg(0, std::ios::beg);

        out.resize(static_cast<std::size_t>(size));
        if (size > 0)
        {
            file.read(out.data(), size);
        }
        return file.good() || file.eof();
    }

    std::string FileSystem::ReadTextFile(const fs::path& path)
    {
        std::string content;
        return ReadTextFile(path, content) ? content : std::string();
    }

    bool FileSystem::WriteTextFile(const fs::path& path, std::string_view content)
    {
        if (path.has_parent_path())
        {
            CreateDirectories(path.parent_path());
        }

        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file.is_open())
        {
            return false;
        }

        file.write(content.data(), static_cast<std::streamsize>(content.size()));
        return file.good();
    }

    bool FileSystem::ReadBinaryFile(const fs::path& path, std::vector<std::uint8_t>& out)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            return false;
        }

        file.seekg(0, std::ios::end);
        const std::streamoff size = file.tellg();
        if (size < 0)
        {
            return false;
        }
        file.seekg(0, std::ios::beg);

        out.resize(static_cast<std::size_t>(size));
        if (size > 0)
        {
            file.read(reinterpret_cast<char*>(out.data()), size);
        }
        return file.good() || file.eof();
    }

    bool FileSystem::WriteBinaryFile(const fs::path& path, const void* data, std::size_t size)
    {
        if (path.has_parent_path())
        {
            CreateDirectories(path.parent_path());
        }

        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file.is_open())
        {
            return false;
        }

        if (size > 0 && data != nullptr)
        {
            file.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        }
        return file.good();
    }
}
