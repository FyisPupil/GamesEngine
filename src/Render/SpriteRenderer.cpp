#define NOMINMAX

#include "SpriteRenderer.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <vector>

#include "OpenGL/SpriteShader.h"
#include "Image/WicImage.h"

#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#define GL_STREAM_DRAW 0x88E0
#define GL_STATIC_DRAW 0x88E4
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_TEXTURE2 0x84C2
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#endif

namespace
{
    // Only what opengl32.dll does not export directly; the 1.1 entry points are linked.
    struct SpriteGL
    {
        GLuint(APIENTRY* createShader)(GLenum) = nullptr;
        void(APIENTRY* shaderSource)(GLuint, GLsizei, const char* const*, const GLint*) = nullptr;
        void(APIENTRY* compileShader)(GLuint) = nullptr;
        void(APIENTRY* getShaderiv)(GLuint, GLenum, GLint*) = nullptr;
        void(APIENTRY* getShaderInfoLog)(GLuint, GLsizei, GLsizei*, char*) = nullptr;
        void(APIENTRY* deleteShader)(GLuint) = nullptr;

        GLuint(APIENTRY* createProgram)() = nullptr;
        void(APIENTRY* attachShader)(GLuint, GLuint) = nullptr;
        void(APIENTRY* linkProgram)(GLuint) = nullptr;
        void(APIENTRY* getProgramiv)(GLuint, GLenum, GLint*) = nullptr;
        void(APIENTRY* getProgramInfoLog)(GLuint, GLsizei, GLsizei*, char*) = nullptr;
        void(APIENTRY* deleteProgram)(GLuint) = nullptr;
        void(APIENTRY* useProgram)(GLuint) = nullptr;

        GLint(APIENTRY* getUniformLocation)(GLuint, const char*) = nullptr;
        void(APIENTRY* uniform1i)(GLint, GLint) = nullptr;
        void(APIENTRY* uniform1f)(GLint, GLfloat) = nullptr;
        void(APIENTRY* uniform2f)(GLint, GLfloat, GLfloat) = nullptr;
        void(APIENTRY* uniform3f)(GLint, GLfloat, GLfloat, GLfloat) = nullptr;
        void(APIENTRY* uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
        void(APIENTRY* uniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*) = nullptr;

        void(APIENTRY* genVertexArrays)(GLsizei, GLuint*) = nullptr;
        void(APIENTRY* bindVertexArray)(GLuint) = nullptr;
        void(APIENTRY* deleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
        void(APIENTRY* genBuffers)(GLsizei, GLuint*) = nullptr;
        void(APIENTRY* bindBuffer)(GLenum, GLuint) = nullptr;
        void(APIENTRY* bufferData)(GLenum, std::ptrdiff_t, const void*, GLenum) = nullptr;
        void(APIENTRY* deleteBuffers)(GLsizei, const GLuint*) = nullptr;
        void(APIENTRY* enableVertexAttribArray)(GLuint) = nullptr;
        void(APIENTRY* vertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
        void(APIENTRY* vertexAttribDivisor)(GLuint, GLuint) = nullptr;
        void(APIENTRY* drawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei) = nullptr;

        void(APIENTRY* activeTexture)(GLenum) = nullptr;
    } gl;

    template <typename T>
    bool loadFunction(T& function, const char* name)
    {
        function = reinterpret_cast<T>(glfwGetProcAddress(name));
        if (function == nullptr)
        {
            std::cerr << "[Sprite] Failed to load " << name << '\n';
            return false;
        }
        return true;
    }

    bool loadFunctions()
    {
        bool loaded = true;
#define LOAD_SPRITE_FUNCTION(member, name) loaded = loadFunction(gl.member, name) && loaded
        LOAD_SPRITE_FUNCTION(createShader, "glCreateShader");
        LOAD_SPRITE_FUNCTION(shaderSource, "glShaderSource");
        LOAD_SPRITE_FUNCTION(compileShader, "glCompileShader");
        LOAD_SPRITE_FUNCTION(getShaderiv, "glGetShaderiv");
        LOAD_SPRITE_FUNCTION(getShaderInfoLog, "glGetShaderInfoLog");
        LOAD_SPRITE_FUNCTION(deleteShader, "glDeleteShader");
        LOAD_SPRITE_FUNCTION(createProgram, "glCreateProgram");
        LOAD_SPRITE_FUNCTION(attachShader, "glAttachShader");
        LOAD_SPRITE_FUNCTION(linkProgram, "glLinkProgram");
        LOAD_SPRITE_FUNCTION(getProgramiv, "glGetProgramiv");
        LOAD_SPRITE_FUNCTION(getProgramInfoLog, "glGetProgramInfoLog");
        LOAD_SPRITE_FUNCTION(deleteProgram, "glDeleteProgram");
        LOAD_SPRITE_FUNCTION(useProgram, "glUseProgram");
        LOAD_SPRITE_FUNCTION(getUniformLocation, "glGetUniformLocation");
        LOAD_SPRITE_FUNCTION(uniform1i, "glUniform1i");
        LOAD_SPRITE_FUNCTION(uniform1f, "glUniform1f");
        LOAD_SPRITE_FUNCTION(uniform2f, "glUniform2f");
        LOAD_SPRITE_FUNCTION(uniform3f, "glUniform3f");
        LOAD_SPRITE_FUNCTION(uniform4f, "glUniform4f");
        LOAD_SPRITE_FUNCTION(uniformMatrix4fv, "glUniformMatrix4fv");
        LOAD_SPRITE_FUNCTION(genVertexArrays, "glGenVertexArrays");
        LOAD_SPRITE_FUNCTION(bindVertexArray, "glBindVertexArray");
        LOAD_SPRITE_FUNCTION(deleteVertexArrays, "glDeleteVertexArrays");
        LOAD_SPRITE_FUNCTION(genBuffers, "glGenBuffers");
        LOAD_SPRITE_FUNCTION(bindBuffer, "glBindBuffer");
        LOAD_SPRITE_FUNCTION(bufferData, "glBufferData");
        LOAD_SPRITE_FUNCTION(deleteBuffers, "glDeleteBuffers");
        LOAD_SPRITE_FUNCTION(enableVertexAttribArray, "glEnableVertexAttribArray");
        LOAD_SPRITE_FUNCTION(vertexAttribPointer, "glVertexAttribPointer");
        LOAD_SPRITE_FUNCTION(vertexAttribDivisor, "glVertexAttribDivisor");
        LOAD_SPRITE_FUNCTION(drawArraysInstanced, "glDrawArraysInstanced");
        LOAD_SPRITE_FUNCTION(activeTexture, "glActiveTexture");
#undef LOAD_SPRITE_FUNCTION
        return loaded;
    }

    GLuint compileShader(GLenum type, const char* source, const char* label)
    {
        const GLuint shader = gl.createShader(type);
        gl.shaderSource(shader, 1, &source, nullptr);
        gl.compileShader(shader);

        GLint compiled = GL_FALSE;
        gl.getShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (compiled == GL_FALSE)
        {
            GLint logLength = 0;
            gl.getShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
            std::vector<char> log(static_cast<std::size_t>(logLength > 0 ? logLength : 1));
            gl.getShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
            std::cerr << "[Sprite] " << label << " shader compilation failed:\n" << log.data() << '\n';
            gl.deleteShader(shader);
            return 0;
        }
        return shader;
    }

    struct Hsv
    {
        float h = 0.0f;
        float s = 0.0f;
        float v = 0.0f;
    };

    void hsvToRgb(float h, float s, float v, unsigned char* outRgb)
    {
        h = h - std::floor(h);
        const float scaled = h * 6.0f;
        const int sector = static_cast<int>(std::floor(scaled)) % 6;
        const float fraction = scaled - std::floor(scaled);
        const float p = v * (1.0f - s);
        const float q = v * (1.0f - s * fraction);
        const float t = v * (1.0f - s * (1.0f - fraction));

        float r = 0.0f;
        float g = 0.0f;
        float b = 0.0f;
        switch (sector)
        {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
        }
        outRgb[0] = static_cast<unsigned char>(std::clamp(r, 0.0f, 1.0f) * 255.0f + 0.5f);
        outRgb[1] = static_cast<unsigned char>(std::clamp(g, 0.0f, 1.0f) * 255.0f + 0.5f);
        outRgb[2] = static_cast<unsigned char>(std::clamp(b, 0.0f, 1.0f) * 255.0f + 0.5f);
    }

    unsigned int uploadRgba(int width, int height, const unsigned char* rgba, bool nearest, bool flipRows)
    {
        std::vector<unsigned char> flipped;
        const unsigned char* source = rgba;
        if (flipRows)
        {
            const std::size_t stride = static_cast<std::size_t>(width) * 4u;
            flipped.resize(stride * static_cast<std::size_t>(height));
            for (int row = 0; row < height; ++row)
            {
                std::memcpy(
                    flipped.data() + static_cast<std::size_t>(row) * stride,
                    rgba + static_cast<std::size_t>(height - 1 - row) * stride,
                    stride);
            }
            source = flipped.data();
        }

        GLuint texture = 0;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        const GLint filter = nearest ? GL_NEAREST : GL_LINEAR;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, source);
        glBindTexture(GL_TEXTURE_2D, 0);
        return texture;
    }
}

namespace fy
{
    namespace
    {
        struct UniformLocations
        {
            GLint view = -1;
            GLint projection = -1;
            GLint lean = -1;
            GLint texel = -1;
            GLint map = -1;
            GLint fogColor = -1;
            GLint fogNear = -1;
            GLint fogFar = -1;
            GLint light = -1;
            GLint time = -1;
            GLint lookPalette = -1;
            GLint aux = -1;
            GLint paletteRows = -1;
        } locations;

        constexpr int InstanceFloatCount = 19;

        void writeInstance(const SpriteInstance& sprite, float* out)
        {
            out[0] = sprite.position.x;
            out[1] = sprite.position.y;
            out[2] = sprite.position.z;
            out[3] = sprite.size.x;
            out[4] = sprite.size.y;
            out[5] = sprite.uv.x;
            out[6] = sprite.uv.y;
            out[7] = sprite.uv.z;
            out[8] = sprite.uv.w;
            out[9] = sprite.fx.x;
            out[10] = sprite.fx.y;
            out[11] = sprite.fx.z;
            out[12] = sprite.fx.w;
            out[13] = sprite.tint.x;
            out[14] = sprite.tint.y;
            out[15] = sprite.tint.z;
            out[16] = sprite.tint.w;
            out[17] = sprite.look.x;
            out[18] = sprite.look.y;
        }
    }

    SpriteRenderer::~SpriteRenderer()
    {
        shutdown();
    }

    bool SpriteRenderer::init()
    {
        if (ready)
        {
            return true;
        }
        if (!loadFunctions())
        {
            std::cerr << "[Sprite] This driver does not expose the required OpenGL entry points\n";
            return false;
        }
        if (!createProgram())
        {
            return false;
        }
        createQuad();
        createInstanceStream();

        if (!createAtlasTexture() || !createPaletteTexture() || !createAuxTexture())
        {
            return false;
        }

        ready = true;
        return true;
    }

    void SpriteRenderer::shutdown()
    {
        if (atlasTexture != 0)
        {
            glDeleteTextures(1, &atlasTexture);
            atlasTexture = 0;
        }
        if (paletteTexture != 0)
        {
            glDeleteTextures(1, &paletteTexture);
            paletteTexture = 0;
        }
        if (auxTexture != 0)
        {
            glDeleteTextures(1, &auxTexture);
            auxTexture = 0;
        }
        if (gl.deleteBuffers != nullptr)
        {
            if (instanceVbo != 0)
            {
                gl.deleteBuffers(1, &instanceVbo);
                instanceVbo = 0;
            }
            if (quadVbo != 0)
            {
                gl.deleteBuffers(1, &quadVbo);
                quadVbo = 0;
            }
        }
        if (gl.deleteVertexArrays != nullptr && quadVao != 0)
        {
            gl.deleteVertexArrays(1, &quadVao);
            quadVao = 0;
        }
        if (gl.deleteProgram != nullptr && program != 0)
        {
            gl.deleteProgram(program);
            program = 0;
        }
        ready = false;
    }

    bool SpriteRenderer::createProgram()
    {
        const GLuint vertexShader = compileShader(GL_VERTEX_SHADER, shader::SpriteVertex, "Vertex");
        if (vertexShader == 0)
        {
            return false;
        }
        const GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, shader::SpriteFragment, "Fragment");
        if (fragmentShader == 0)
        {
            gl.deleteShader(vertexShader);
            return false;
        }

        program = gl.createProgram();
        gl.attachShader(program, vertexShader);
        gl.attachShader(program, fragmentShader);
        gl.linkProgram(program);
        gl.deleteShader(vertexShader);
        gl.deleteShader(fragmentShader);

        GLint linked = GL_FALSE;
        gl.getProgramiv(program, GL_LINK_STATUS, &linked);
        if (linked == GL_FALSE)
        {
            GLint logLength = 0;
            gl.getProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
            std::vector<char> log(static_cast<std::size_t>(logLength > 0 ? logLength : 1));
            gl.getProgramInfoLog(program, static_cast<GLsizei>(log.size()), nullptr, log.data());
            std::cerr << "[Sprite] Program linking failed:\n" << log.data() << '\n';
            return false;
        }

        locations.view = gl.getUniformLocation(program, "viewMatrix");
        locations.projection = gl.getUniformLocation(program, "projectionMatrix");
        locations.lean = gl.getUniformLocation(program, "uLean");
        locations.texel = gl.getUniformLocation(program, "uTexel");
        locations.map = gl.getUniformLocation(program, "map");
        locations.fogColor = gl.getUniformLocation(program, "uFogColor");
        locations.fogNear = gl.getUniformLocation(program, "uFogNear");
        locations.fogFar = gl.getUniformLocation(program, "uFogFar");
        locations.light = gl.getUniformLocation(program, "uLight");
        locations.time = gl.getUniformLocation(program, "uTime");
        locations.lookPalette = gl.getUniformLocation(program, "uLookPal");
        locations.aux = gl.getUniformLocation(program, "uAux");
        locations.paletteRows = gl.getUniformLocation(program, "uPalRows");
        return true;
    }

    void SpriteRenderer::createQuad()
    {
        // position (unit quad, the shader multiplies by iSize), uv (0,0 bottom-left).
        constexpr float vertices[] = {
            -0.5f, -0.5f, 0.0f, 0.0f,
             0.5f, -0.5f, 1.0f, 0.0f,
            -0.5f,  0.5f, 0.0f, 1.0f,
             0.5f,  0.5f, 1.0f, 1.0f
        };

        gl.genVertexArrays(1, &quadVao);
        gl.genBuffers(1, &quadVbo);
        gl.bindVertexArray(quadVao);
        gl.bindBuffer(GL_ARRAY_BUFFER, quadVbo);
        gl.bufferData(GL_ARRAY_BUFFER, static_cast<std::ptrdiff_t>(sizeof(vertices)), vertices, GL_STATIC_DRAW);

        gl.enableVertexAttribArray(0);
        gl.vertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
        gl.enableVertexAttribArray(1);
        gl.vertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));
        gl.bindVertexArray(0);
    }

    void SpriteRenderer::createInstanceStream()
    {
        const GLsizei stride = InstanceFloatCount * static_cast<GLsizei>(sizeof(float));
        gl.genBuffers(1, &instanceVbo);
        gl.bindBuffer(GL_ARRAY_BUFFER, instanceVbo);
        gl.bufferData(GL_ARRAY_BUFFER, static_cast<std::ptrdiff_t>(stride) * 256, nullptr, GL_STREAM_DRAW);

        // The instance buffer keeps its own VAO so the quad's attribute state stays untouched.
        gl.bindVertexArray(quadVao);
        gl.bindBuffer(GL_ARRAY_BUFFER, instanceVbo);

        struct Layout
        {
            GLuint index;
            GLint components;
            std::size_t offset;
        };
        const Layout layout[] = {
            { 2, 3, 0 },
            { 3, 2, 3 * sizeof(float) },
            { 4, 4, 5 * sizeof(float) },
            { 5, 4, 9 * sizeof(float) },
            { 6, 4, 13 * sizeof(float) },
            { 7, 2, 17 * sizeof(float) }
        };
        for (const Layout& entry : layout)
        {
            gl.enableVertexAttribArray(entry.index);
            gl.vertexAttribPointer(
                entry.index,
                entry.components,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(entry.offset));
            gl.vertexAttribDivisor(entry.index, 1);
        }

        gl.bindVertexArray(0);
    }

    void SpriteRenderer::setCamera(const math::Vec3& eye, const math::Vec3& target, float fovYDegrees,
                                   float aspect, float zNear, float zFar)
    {
        view = math::lookAt(eye, target, { 0.0f, 1.0f, 0.0f });
        const float fovRadians = fovYDegrees * 3.14159265358979323846f / 180.0f;
        projection = math::perspective(fovRadians, aspect, zNear, zFar);
    }

    bool SpriteRenderer::createAtlasTexture()
    {
        buildDemoAtlas();
        // The looks read per-texel (outlines are one texel wide), so the atlas has to stay
        // coarse enough for a texel to land on screen pixels. 128 texel cells are drawn and
        // then box-filtered down to 64.
        reduceAtlas(2);
        atlasTexture = uploadRgba(atlasWidth, atlasHeight, atlasPixels.data(), true, true);
        if (atlasTexture == 0)
        {
            std::cerr << "[Sprite] Could not upload the sprite atlas\n";
            return false;
        }
        return true;
    }

    bool SpriteRenderer::setAtlas(const std::filesystem::path& pngPath)
    {
        if (!ready)
        {
            return false;
        }

        image::Image decoded;
        if (!image::decodePng(pngPath, decoded) || decoded.width == 0 || decoded.height == 0)
        {
            return false;
        }

        atlasWidth = static_cast<int>(decoded.width);
        atlasHeight = static_cast<int>(decoded.height);
        atlasPixels = std::move(decoded.rgba);

        if (atlasTexture != 0)
        {
            glDeleteTextures(1, &atlasTexture);
            atlasTexture = 0;
        }
        if (auxTexture != 0)
        {
            glDeleteTextures(1, &auxTexture);
            auxTexture = 0;
        }

        atlasTexture = uploadRgba(atlasWidth, atlasHeight, atlasPixels.data(), true, true);
        if (atlasTexture == 0)
        {
            std::cerr << "[Sprite] Could not upload " << pngPath.string() << '\n';
            return false;
        }
        return createAuxTexture();
    }

    void SpriteRenderer::reduceAtlas(int factor)
    {
        if (factor <= 1 || atlasWidth < factor || atlasHeight < factor)
        {
            return;
        }

        const int reducedWidth = atlasWidth / factor;
        const int reducedHeight = atlasHeight / factor;
        std::vector<unsigned char> reduced(static_cast<std::size_t>(reducedWidth) * reducedHeight * 4u, 0);

        for (int y = 0; y < reducedHeight; ++y)
        {
            for (int x = 0; x < reducedWidth; ++x)
            {
                float alphaSum = 0.0f;
                float redSum = 0.0f;
                float greenSum = 0.0f;
                float blueSum = 0.0f;
                for (int sampleY = 0; sampleY < factor; ++sampleY)
                {
                    for (int sampleX = 0; sampleX < factor; ++sampleX)
                    {
                        const std::size_t sourceIndex =
                            (static_cast<std::size_t>(y * factor + sampleY) * atlasWidth + (x * factor + sampleX)) * 4u;
                        const float alpha = atlasPixels[sourceIndex + 3] / 255.0f;
                        alphaSum += alpha;
                        redSum += atlasPixels[sourceIndex + 0] * alpha;
                        greenSum += atlasPixels[sourceIndex + 1] * alpha;
                        blueSum += atlasPixels[sourceIndex + 2] * alpha;
                    }
                }

                const float sampleCount = static_cast<float>(factor * factor);
                const std::size_t destinationIndex = (static_cast<std::size_t>(y) * reducedWidth + x) * 4u;
                if (alphaSum > 0.0f)
                {
                    reduced[destinationIndex + 0] = static_cast<unsigned char>(redSum / alphaSum + 0.5f);
                    reduced[destinationIndex + 1] = static_cast<unsigned char>(greenSum / alphaSum + 0.5f);
                    reduced[destinationIndex + 2] = static_cast<unsigned char>(blueSum / alphaSum + 0.5f);
                }
                reduced[destinationIndex + 3] = static_cast<unsigned char>(alphaSum / sampleCount * 255.0f + 0.5f);
            }
        }

        atlasWidth = reducedWidth;
        atlasHeight = reducedHeight;
        atlasPixels.swap(reduced);
    }

    void SpriteRenderer::buildDemoAtlas()
    {
        constexpr int Cell = 128;
        constexpr int Cells = 2;
        atlasWidth = Cell * Cells;
        atlasHeight = Cell * Cells;
        atlasPixels.assign(static_cast<std::size_t>(atlasWidth) * atlasHeight * 4u, 0);

        const float hues[4] = { 0.04f, 0.55f, 0.33f, 0.78f };

        auto blend = [this](int x, int y, const unsigned char rgb[3], float alpha)
        {
            if (x < 0 || y < 0 || x >= atlasWidth || y >= atlasHeight || alpha <= 0.0f)
            {
                return;
            }
            unsigned char* pixel = atlasPixels.data() + (static_cast<std::size_t>(y) * atlasWidth + x) * 4u;
            const float existing = pixel[3] / 255.0f;
            const float weight = alpha + existing * (1.0f - alpha);
            if (weight <= 0.0f)
            {
                return;
            }
            for (int channel = 0; channel < 3; ++channel)
            {
                const float value = (rgb[channel] / 255.0f) * alpha + (pixel[channel] / 255.0f) * existing * (1.0f - alpha);
                pixel[channel] = static_cast<unsigned char>(std::clamp(value / weight, 0.0f, 1.0f) * 255.0f + 0.5f);
            }
            pixel[3] = static_cast<unsigned char>(std::clamp(weight, 0.0f, 1.0f) * 255.0f + 0.5f);
        };

        auto ellipse = [&blend](float centerX, float centerY, float radiusX, float radiusY,
                                const unsigned char rgb[3], float alpha,
                                int originX, int originY, int cell)
        {
            const int minX = static_cast<int>(std::floor(centerX - radiusX));
            const int maxX = static_cast<int>(std::ceil(centerX + radiusX));
            const int minY = static_cast<int>(std::floor(centerY - radiusY));
            const int maxY = static_cast<int>(std::ceil(centerY + radiusY));
            for (int y = minY; y <= maxY; ++y)
            {
                for (int x = minX; x <= maxX; ++x)
                {
                    const float nx = (x + 0.5f - centerX) / radiusX;
                    const float ny = (y + 0.5f - centerY) / radiusY;
                    const float distance = nx * nx + ny * ny;
                    if (distance > 1.0f)
                    {
                        continue;
                    }
                    // Soft edge over roughly one pixel keeps the silhouette readable at any zoom.
                    const float edge = std::clamp((1.0f - std::sqrt(distance)) * radiusX * 0.5f, 0.0f, 1.0f);
                    if (x < 0 || y < 0 || x >= cell || y >= cell)
                    {
                        continue;
                    }
                    blend(originX + x, originY + y, rgb, alpha * edge);
                }
            }
        };

        for (int index = 0; index < 4; ++index)
        {
            const int originX = (index % Cells) * Cell;
            const int originY = (index / Cells) * Cell;
            const float hue = hues[index];

            unsigned char body[3];
            unsigned char belly[3];
            unsigned char ear[3];
            unsigned char foot[3];
            unsigned char eye[3] = { 18, 16, 24 };
            unsigned char glint[3] = { 245, 245, 250 };

            hsvToRgb(hue, 0.52f, 0.86f, body);
            hsvToRgb(hue, 0.16f, 0.96f, belly);
            hsvToRgb(hue + 0.02f, 0.60f, 0.62f, ear);
            hsvToRgb(hue + 0.01f, 0.55f, 0.70f, foot);

            // Feet, body, ears, eyes: painted back to front.
            ellipse(48.0f, 104.0f, 13.0f, 9.0f, foot, 1.0f, originX, originY, Cell);
            ellipse(80.0f, 104.0f, 13.0f, 9.0f, foot, 1.0f, originX, originY, Cell);
            ellipse(44.0f, 30.0f, 13.0f, 15.0f, ear, 1.0f, originX, originY, Cell);
            ellipse(84.0f, 30.0f, 13.0f, 15.0f, ear, 1.0f, originX, originY, Cell);
            ellipse(64.0f, 66.0f, 40.0f, 44.0f, body, 1.0f, originX, originY, Cell);
            ellipse(64.0f, 86.0f, 24.0f, 21.0f, belly, 0.92f, originX, originY, Cell);
            ellipse(52.0f, 58.0f, 5.0f, 6.0f, eye, 1.0f, originX, originY, Cell);
            ellipse(76.0f, 58.0f, 5.0f, 6.0f, eye, 1.0f, originX, originY, Cell);
            ellipse(53.5f, 56.0f, 1.6f, 1.8f, glint, 0.9f, originX, originY, Cell);
            ellipse(77.5f, 56.0f, 1.6f, 1.8f, glint, 0.9f, originX, originY, Cell);
        }
    }

    bool SpriteRenderer::createPaletteTexture()
    {
        // Four ramp stops per row; each look samples its own row (vLook.y).
        palettePixels.assign(static_cast<std::size_t>(4) * paletteRowCount * 4u, 0);
        for (int row = 0; row < paletteRowCount; ++row)
        {
            const float goldenRatio = 0.6180339887f;
            const float hue = std::fmod(row * goldenRatio, 1.0f);

            struct Stop
            {
                float saturation;
                float value;
            };
            // Row 27 is the relief look: its five materials live in rows 27..31.
            const Stop reliefStops[4] = {
                { 0.72f, 0.20f }, { 0.62f, 0.52f }, { 0.46f, 0.78f }, { 0.20f, 0.98f }
            };
            const Stop normalStops[4] = {
                { 0.80f, 0.20f }, { 0.70f, 0.48f }, { 0.55f, 0.76f }, { 0.22f, 0.98f }
            };
            const bool relief = row >= 27 && row <= 31;
            const Stop* stops = relief ? reliefStops : normalStops;
            const float rowHue = relief ? (0.09f + (row - 27) * 0.012f) : hue;

            for (int column = 0; column < 4; ++column)
            {
                unsigned char rgb[3] = { 0, 0, 0 };
                hsvToRgb(rowHue, stops[column].saturation, stops[column].value, rgb);
                unsigned char* pixel = palettePixels.data() + (static_cast<std::size_t>(row) * 4u + column) * 4u;
                pixel[0] = rgb[0];
                pixel[1] = rgb[1];
                pixel[2] = rgb[2];
                pixel[3] = 255;
            }
        }

        paletteTexture = uploadRgba(4, paletteRowCount, palettePixels.data(), true, false);
        return paletteTexture != 0;
    }

    bool SpriteRenderer::createAuxTexture()
    {
        const std::size_t pixelCount = static_cast<std::size_t>(atlasWidth) * atlasHeight;
        auxPixels.assign(pixelCount * 4u, 0);

        auto alphaAt = [this](int x, int y) -> float
        {
            if (x < 0 || y < 0 || x >= atlasWidth || y >= atlasHeight)
            {
                return 0.0f;
            }
            return atlasPixels[(static_cast<std::size_t>(y) * atlasWidth + x) * 4u + 3] / 255.0f;
        };

        // Distance to the silhouette edge, capped: it drives the fake height field.
        auto edgeDistance = [&alphaAt](int x, int y) -> int
        {
            if (alphaAt(x, y) < 0.5f)
            {
                return 0;
            }
            int distance = 12;
            const int stepX[4] = { 1, -1, 0, 0 };
            const int stepY[4] = { 0, 0, 1, -1 };
            for (int direction = 0; direction < 4; ++direction)
            {
                for (int step = 1; step <= 12; ++step)
                {
                    if (alphaAt(x + stepX[direction] * step, y + stepY[direction] * step) < 0.5f)
                    {
                        distance = std::min(distance, step);
                        break;
                    }
                }
            }
            return distance;
        };

        std::vector<float> height(pixelCount, 0.0f);
        std::vector<int> distance(pixelCount, 0);
        for (int y = 0; y < atlasHeight; ++y)
        {
            for (int x = 0; x < atlasWidth; ++x)
            {
                const std::size_t index = static_cast<std::size_t>(y) * atlasWidth + x;
                const int edge = edgeDistance(x, y);
                distance[index] = edge;
                height[index] = alphaAt(x, y) < 0.5f ? 0.0f : std::clamp(edge / 6.0f, 0.0f, 1.0f);
            }
        }

        auto hash = [](int x, int y) -> float
        {
            const float value = std::sin(x * 12.9898f + y * 78.233f) * 43758.5453f;
            return value - std::floor(value);
        };

        for (int y = 0; y < atlasHeight; ++y)
        {
            for (int x = 0; x < atlasWidth; ++x)
            {
                const std::size_t index = static_cast<std::size_t>(y) * atlasWidth + x;
                const float alpha = alphaAt(x, y);
                if (alpha < 0.5f)
                {
                    continue;
                }

                const float left = height[index - (x > 0 ? 1u : 0u)];
                const float right = height[index + (x + 1 < atlasWidth ? 1u : 0u)];
                const float up = height[index - (y > 0 ? static_cast<std::size_t>(atlasWidth) : 0u)];
                const float down = height[index + (y + 1 < atlasHeight ? static_cast<std::size_t>(atlasWidth) : 0u)];

                float normalX = -(right - left) * 3.0f;
                float normalY = -(down - up) * 3.0f;
                const float normalZ = 1.0f;
                const float length = std::sqrt(normalX * normalX + normalY * normalY + normalZ * normalZ);
                normalX /= length;
                normalY /= length;

                const int edge = distance[index];
                const int region = edge < 2 ? 3 : (hash(x / 3, y / 3) > 0.72f ? 2 : 1);
                const int tone = y < atlasHeight / 2 ? 2 : 1;
                const int occlusion = static_cast<int>(std::clamp(edge / 8.0f, 0.0f, 1.0f) * 7.0f + 0.5f);

                unsigned char* pixel = auxPixels.data() + index * 4u;
                pixel[0] = static_cast<unsigned char>(std::clamp(normalX * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f + 0.5f);
                pixel[1] = static_cast<unsigned char>(std::clamp(normalY * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f + 0.5f);
                pixel[2] = static_cast<unsigned char>(std::clamp(region * 32 + tone * 8 + occlusion, 0, 255));
                pixel[3] = 255;
            }
        }

        auxTexture = uploadRgba(atlasWidth, atlasHeight, auxPixels.data(), true, true);
        return auxTexture != 0;
    }

    void SpriteRenderer::draw(const std::vector<SpriteInstance>& sprites, float lean)
    {
        if (!ready || sprites.empty())
        {
            return;
        }
        leanFactor = lean;

        gl.useProgram(program);

        gl.uniformMatrix4fv(locations.view, 1, GL_FALSE, view.m);
        gl.uniformMatrix4fv(locations.projection, 1, GL_FALSE, projection.m);
        gl.uniform1f(locations.lean, leanFactor);
        gl.uniform2f(locations.texel, 1.0f / static_cast<float>(atlasWidth), 1.0f / static_cast<float>(atlasHeight));
        gl.uniform3f(locations.fogColor, fogColor.x, fogColor.y, fogColor.z);
        gl.uniform1f(locations.fogNear, fogNear);
        gl.uniform1f(locations.fogFar, fogFar);
        gl.uniform3f(locations.light, lightColor.x, lightColor.y, lightColor.z);
        gl.uniform1f(locations.time, timeSeconds);
        gl.uniform1f(locations.paletteRows, static_cast<float>(paletteRowCount));

        gl.activeTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atlasTexture);
        gl.uniform1i(locations.map, 0);

        gl.activeTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, paletteTexture);
        gl.uniform1i(locations.lookPalette, 1);

        gl.activeTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, auxTexture);
        gl.uniform1i(locations.aux, 2);

        gl.activeTexture(GL_TEXTURE0);

        std::vector<float> instances(sprites.size() * InstanceFloatCount);
        for (std::size_t index = 0; index < sprites.size(); ++index)
        {
            writeInstance(sprites[index], instances.data() + index * InstanceFloatCount);
        }

        gl.bindVertexArray(quadVao);
        gl.bindBuffer(GL_ARRAY_BUFFER, instanceVbo);
        gl.bufferData(
            GL_ARRAY_BUFFER,
            static_cast<std::ptrdiff_t>(instances.size() * sizeof(float)),
            instances.data(),
            GL_STREAM_DRAW);

        gl.drawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(sprites.size()));

        gl.bindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
}
