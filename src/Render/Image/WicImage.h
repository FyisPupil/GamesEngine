#pragma once

// Thin Windows Imaging Component wrapper: PNG decode/encode to a plain RGBA8 buffer.
// Kept apart from the GL code so both the demo quad and the sprite renderer can use it.

#include <cstdint>
#include <filesystem>
#include <vector>

namespace fy::image
{
    struct Image
    {
        unsigned width = 0;
        unsigned height = 0;
        // Top-down RGBA8, 4 bytes per pixel.
        std::vector<std::uint8_t> rgba;

        std::size_t stride() const { return static_cast<std::size_t>(width) * 4u; }
        bool empty() const { return width == 0 || height == 0 || rgba.empty(); }
    };

    bool decodePng(const std::filesystem::path& path, Image& outImage);

    // Flips vertically when flipY is set (use it for glReadPixels output, which is bottom-up).
    bool encodePng(const std::filesystem::path& path, const Image& image, bool flipY = false);
}
