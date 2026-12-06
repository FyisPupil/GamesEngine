#pragma once

// Instanced billboard sprite renderer for the ported sprite shader.
//
// One draw call for any number of sprites: a 4-vertex quad expanded in the vertex
// shader plus a per-instance stream carrying iPos/iSize/iUV/iFx/iTint/iLook, exactly
// the attributes the shader expects.

#include <filesystem>
#include <vector>

#include "Math.h"

namespace fy
{
    // 19 floats, matching the instance stream layout the VAO describes.
    struct SpriteInstance
    {
        math::Vec3 position{};      // iPos: world-space anchor
        math::Vec2 size{ 1.0f, 1.0f }; // iSize: world-space width/height
        math::Vec4 uv{ 0.0f, 0.0f, 1.0f, 1.0f }; // iUV: atlas rect (x0, y0, x1, y1)
        math::Vec4 fx{ 0.0f, 0.0f, 0.0f, 0.0f };  // iFx: x hit flash, y dissolve, z outline code, w squash
        math::Vec4 tint{ 0.0f, 0.0f, 0.0f, 0.0f }; // iTint: rgb status tint, w strength (negative = shiny form)
        math::Vec2 look{ 0.0f, 0.0f };             // iLook: x look style, y palette row
    };

    class SpriteRenderer
    {
    public:
        SpriteRenderer() = default;
        ~SpriteRenderer();

        SpriteRenderer(const SpriteRenderer&) = delete;
        SpriteRenderer& operator=(const SpriteRenderer&) = delete;

        bool init();
        void shutdown();

        // Camera in world space; fovY in degrees.
        void setCamera(const math::Vec3& eye, const math::Vec3& target, float fovYDegrees,
                       float aspect, float zNear = 0.1f, float zFar = 200.0f);

        void setTime(float seconds) { timeSeconds = seconds; }
        void setLight(const math::Vec3& light) { lightColor = light; }
        void setFog(const math::Vec3& color, float nearDistance, float farDistance)
        {
            fogColor = color;
            fogNear = nearDistance;
            fogFar = farDistance;
        }

        // lean = 0 keeps the sprites upright, 1 makes them face the camera fully.
        void draw(const std::vector<SpriteInstance>& sprites, float lean = 0.35f);

        // Replaces the generated demo atlas with a PNG and rebuilds the relief aux map from
        // its alpha. The shader reads the atlas with nearest sampling, so keep the sprites
        // pixel-aligned (a texel should land on whole screen pixels).
        bool setAtlas(const std::filesystem::path& pngPath);

        // Palette texture height, i.e. the row count the shader divides by.
        float paletteRows() const { return static_cast<float>(paletteRowCount); }

    private:
        bool createProgram();
        void createQuad();
        void createInstanceStream();
        bool createPaletteTexture();
        bool createAtlasTexture();
        bool createAuxTexture();
        void buildDemoAtlas();
        void reduceAtlas(int factor);

        unsigned int program = 0;
        unsigned int quadVao = 0;
        unsigned int quadVbo = 0;
        unsigned int instanceVbo = 0;
        unsigned int atlasTexture = 0;
        unsigned int paletteTexture = 0;
        unsigned int auxTexture = 0;

        int atlasWidth = 0;
        int atlasHeight = 0;
        int paletteRowCount = 64;

        std::vector<unsigned char> atlasPixels;
        std::vector<unsigned char> auxPixels;
        std::vector<unsigned char> palettePixels;

        math::Mat4 view{};
        math::Mat4 projection{};
        math::Vec3 lightColor{ 1.0f, 1.0f, 1.0f };
        math::Vec3 fogColor{ 0.0f, 0.0f, 0.0f };
        float fogNear = 1.0e4f;
        float fogFar = 1.0e5f;
        float timeSeconds = 0.0f;
        float leanFactor = 0.35f;

        bool ready = false;
    };
}
