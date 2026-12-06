#define NOMINMAX
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include "GraphicEngine.h"
#include "Render/Image/WicImage.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <limits>
#include <vector>

#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_TRIANGLE_STRIP 0x0005
#define GL_TEXTURE0 0x84C0
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_RGBA8 0x8058
#endif

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace
{
    using Microsoft::WRL::ComPtr;

    struct OpenGLFunctions
    {
        GLuint(APIENTRY* createShader)(GLenum) = nullptr;
        void(APIENTRY* shaderSource)(GLuint, GLsizei, const char* const*, const GLint*) = nullptr;
        void(APIENTRY* compileShader)(GLuint) = nullptr;
        void(APIENTRY* getShaderiv)(GLuint, GLenum, GLint*) = nullptr;
        void(APIENTRY* getShaderInfoLog)(GLuint, GLsizei, GLsizei*, char*) = nullptr;
        void(APIENTRY* deleteShader)(GLuint) = nullptr;
        GLuint(APIENTRY* createProgram)() = nullptr;
        void(APIENTRY* attachShader)(GLuint, GLuint) = nullptr;
        void(APIENTRY* bindAttribLocation)(GLuint, GLuint, const char*) = nullptr;
        void(APIENTRY* linkProgram)(GLuint) = nullptr;
        void(APIENTRY* getProgramiv)(GLuint, GLenum, GLint*) = nullptr;
        void(APIENTRY* getProgramInfoLog)(GLuint, GLsizei, GLsizei*, char*) = nullptr;
        void(APIENTRY* deleteProgram)(GLuint) = nullptr;
        void(APIENTRY* useProgram)(GLuint) = nullptr;
        GLint(APIENTRY* getUniformLocation)(GLuint, const char*) = nullptr;
        void(APIENTRY* uniform1i)(GLint, GLint) = nullptr;
        void(APIENTRY* genVertexArrays)(GLsizei, GLuint*) = nullptr;
        void(APIENTRY* bindVertexArray)(GLuint) = nullptr;
        void(APIENTRY* deleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
        void(APIENTRY* genBuffers)(GLsizei, GLuint*) = nullptr;
        void(APIENTRY* bindBuffer)(GLenum, GLuint) = nullptr;
        void(APIENTRY* bufferData)(GLenum, std::ptrdiff_t, const void*, GLenum) = nullptr;
        void(APIENTRY* deleteBuffers)(GLsizei, const GLuint*) = nullptr;
        void(APIENTRY* enableVertexAttribArray)(GLuint) = nullptr;
        void(APIENTRY* vertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
        void(APIENTRY* drawArrays)(GLenum, GLint, GLsizei) = nullptr;
        void(APIENTRY* activeTexture)(GLenum) = nullptr;
        void(APIENTRY* texStorage2D)(GLenum, GLsizei, GLenum, GLsizei, GLsizei) = nullptr;
        void(APIENTRY* texSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*) = nullptr;
    } gl;

    template <typename T>
    bool loadOpenGLFunction(T& function, const char* name)
    {
        function = reinterpret_cast<T>(glfwGetProcAddress(name));
        if (function == nullptr)
        {
            std::cerr << "[OpenGL] Failed to load " << name << '\n';
            return false;
        }
        return true;
    }

    bool loadOpenGLFunctions()
    {
        bool loaded = true;
#define LOAD_GL_FUNCTION(member, name) loaded = loadOpenGLFunction(gl.member, name) && loaded
        LOAD_GL_FUNCTION(createShader, "glCreateShader");
        LOAD_GL_FUNCTION(shaderSource, "glShaderSource");
        LOAD_GL_FUNCTION(compileShader, "glCompileShader");
        LOAD_GL_FUNCTION(getShaderiv, "glGetShaderiv");
        LOAD_GL_FUNCTION(getShaderInfoLog, "glGetShaderInfoLog");
        LOAD_GL_FUNCTION(deleteShader, "glDeleteShader");
        LOAD_GL_FUNCTION(createProgram, "glCreateProgram");
        LOAD_GL_FUNCTION(attachShader, "glAttachShader");
        LOAD_GL_FUNCTION(bindAttribLocation, "glBindAttribLocation");
        LOAD_GL_FUNCTION(linkProgram, "glLinkProgram");
        LOAD_GL_FUNCTION(getProgramiv, "glGetProgramiv");
        LOAD_GL_FUNCTION(getProgramInfoLog, "glGetProgramInfoLog");
        LOAD_GL_FUNCTION(deleteProgram, "glDeleteProgram");
        LOAD_GL_FUNCTION(useProgram, "glUseProgram");
        LOAD_GL_FUNCTION(getUniformLocation, "glGetUniformLocation");
        LOAD_GL_FUNCTION(uniform1i, "glUniform1i");
        LOAD_GL_FUNCTION(genVertexArrays, "glGenVertexArrays");
        LOAD_GL_FUNCTION(bindVertexArray, "glBindVertexArray");
        LOAD_GL_FUNCTION(deleteVertexArrays, "glDeleteVertexArrays");
        LOAD_GL_FUNCTION(genBuffers, "glGenBuffers");
        LOAD_GL_FUNCTION(bindBuffer, "glBindBuffer");
        LOAD_GL_FUNCTION(bufferData, "glBufferData");
        LOAD_GL_FUNCTION(deleteBuffers, "glDeleteBuffers");
        LOAD_GL_FUNCTION(enableVertexAttribArray, "glEnableVertexAttribArray");
        LOAD_GL_FUNCTION(vertexAttribPointer, "glVertexAttribPointer");
        LOAD_GL_FUNCTION(drawArrays, "glDrawArrays");
        LOAD_GL_FUNCTION(activeTexture, "glActiveTexture");
        LOAD_GL_FUNCTION(texStorage2D, "glTexStorage2D");
        LOAD_GL_FUNCTION(texSubImage2D, "glTexSubImage2D");
#undef LOAD_GL_FUNCTION
        return loaded;
    }

    GLuint compileShader(GLenum type, const char* source)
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
            std::vector<char> log(static_cast<size_t>(logLength > 0 ? logLength : 1));
            gl.getShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
            std::cerr << "[OpenGL] Shader compilation failed: " << log.data() << '\n';
            gl.deleteShader(shader);
            return 0;
        }
        return shader;
    }

    bool decodePng(const std::filesystem::path& path, std::vector<GEubyte>& pixels, UINT& width, UINT& height)
    {
        const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(comResult) && comResult != RPC_E_CHANGED_MODE)
        {
            std::cerr << "[Image] COM initialization failed (HRESULT 0x"
                      << std::hex << comResult << std::dec << ")\n";
            return false;
        }
        const bool uninitializeCom = SUCCEEDED(comResult);
        struct ComCleanup
        {
            bool active;
            ~ComCleanup()
            {
                if (active)
                {
                    CoUninitialize();
                }
            }
        } comCleanup{ uninitializeCom };

        ComPtr<IWICImagingFactory> factory;
        HRESULT result = CoCreateInstance(
            CLSID_WICImagingFactory,
            nullptr,
            CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&factory));
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not create the Windows Imaging Component factory\n";
            return false;
        }

        ComPtr<IWICBitmapDecoder> decoder;
        result = factory->CreateDecoderFromFilename(
            path.c_str(),
            nullptr,
            GENERIC_READ,
            WICDecodeMetadataCacheOnLoad,
            &decoder);
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not open " << path.string()
                      << " (HRESULT 0x" << std::hex << result << std::dec << ")\n";
            return false;
        }

        ComPtr<IWICBitmapFrameDecode> frame;
        result = decoder->GetFrame(0, &frame);
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not read the PNG frame\n";
            return false;
        }

        result = frame->GetSize(&width, &height);
        if (FAILED(result) || width == 0 || height == 0 ||
            width > static_cast<UINT>(std::numeric_limits<GLsizei>::max()) ||
            height > static_cast<UINT>(std::numeric_limits<GLsizei>::max()) ||
            width > std::numeric_limits<UINT>::max() / 4 ||
            height > std::numeric_limits<UINT>::max() / (width * 4))
        {
            std::cerr << "[Image] PNG has invalid or unsupported dimensions\n";
            return false;
        }

        ComPtr<IWICFormatConverter> converter;
        result = factory->CreateFormatConverter(&converter);
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not create a PNG pixel converter\n";
            return false;
        }
        result = converter->Initialize(
            frame.Get(),
            GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone,
            nullptr,
            0.0,
            WICBitmapPaletteTypeCustom);
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not convert the PNG to RGBA pixels\n";
            return false;
        }

        const UINT stride = width * 4;
        pixels.resize(static_cast<size_t>(stride) * height);
        result = converter->CopyPixels(
            nullptr,
            stride,
            static_cast<UINT>(pixels.size()),
            pixels.data());
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not decode PNG pixel data\n";
            return false;
        }
        return true;
    }
}

namespace fy
{
    GraphicEngine::GraphicEngine(GEfloat width, GEfloat height, GEstring title, GEbool hiddenWindow)
    {
        hidden = hiddenWindow;
        window = std::make_unique<GEwindow>(nullptr, width, height, title);
        initialized = initialize();
        if (!initialized)
        {
            std::cerr << "[GraphicEngine] Failed to initialize\n";
        }
    }

    GraphicEngine::~GraphicEngine()
    {
        releaseGraphicsResources();
        if (window && window->window)
        {
            platform::shutdown_glfw(window->window);
        }
    }

    GEbool GraphicEngine::initialize()
    {
        if (!platform::init_glfw_and_opengl(
                window->width,
                window->height,
                window->title.c_str(),
                &window->window,
                hidden == GEfalse))
        {
            std::cerr << "[GraphicEngine] Failed to initialize GLFW and OpenGL\n";
            return GEfalse;
        }
        if (!loadOpenGLFunctions() || !createTextureAndRectangle())
        {
            return GEfalse;
        }

        // The sprite shader replaces the fullscreen quad when it compiles; a driver problem
        // must not take the old demo down with it, so the failure only downgrades the scene.
        if (spriteRenderer.init())
        {
            useSpritePath = GEtrue;
            buildShowcaseScene();
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);
        }
        else
        {
            std::cerr << "[GraphicEngine] Sprite shader unavailable, falling back to the quad demo\n";
        }
        return GEtrue;
    }

    GEbool GraphicEngine::createTextureAndRectangle()
    {
        const char* vertexSource = R"(
            #version 330 core
            layout (location = 0) in vec2 position;
            layout (location = 1) in vec2 textureCoordinate;
            out vec2 uv;
            void main()
            {
                gl_Position = vec4(position, 0.0, 1.0);
                uv = textureCoordinate;
            }
        )";
        const char* fragmentSource = R"(
            #version 330 core
            in vec2 uv;
            out vec4 color;
            uniform sampler2D imageTexture;
            void main()
            {
                color = texture(imageTexture, uv);
            }
        )";

        const GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
        if (vertexShader == 0)
        {
            return GEfalse;
        }
        const GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
        if (fragmentShader == 0)
        {
            gl.deleteShader(vertexShader);
            return GEfalse;
        }

        shaderProgram = gl.createProgram();
        gl.attachShader(shaderProgram, vertexShader);
        gl.attachShader(shaderProgram, fragmentShader);
        gl.bindAttribLocation(shaderProgram, 0, "position");
        gl.bindAttribLocation(shaderProgram, 1, "textureCoordinate");
        gl.linkProgram(shaderProgram);
        gl.deleteShader(vertexShader);
        gl.deleteShader(fragmentShader);

        GLint linked = GL_FALSE;
        gl.getProgramiv(shaderProgram, GL_LINK_STATUS, &linked);
        if (linked == GL_FALSE)
        {
            GLint logLength = 0;
            gl.getProgramiv(shaderProgram, GL_INFO_LOG_LENGTH, &logLength);
            std::vector<char> log(static_cast<size_t>(logLength > 0 ? logLength : 1));
            gl.getProgramInfoLog(shaderProgram, static_cast<GLsizei>(log.size()), nullptr, log.data());
            std::cerr << "[OpenGL] Shader program linking failed: " << log.data() << '\n';
            return GEfalse;
        }

        constexpr std::array<GEfloat, 16> vertices = {
            -0.5f, -0.5f, 0.0f, 1.0f,
             0.5f, -0.5f, 1.0f, 1.0f,
            -0.5f,  0.5f, 0.0f, 0.0f,
             0.5f,  0.5f, 1.0f, 0.0f
        };
        gl.genVertexArrays(1, &vertexArray);
        gl.genBuffers(1, &vertexBuffer);
        gl.bindVertexArray(vertexArray);
        gl.bindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
        gl.bufferData(
            GL_ARRAY_BUFFER,
            static_cast<std::ptrdiff_t>(vertices.size() * sizeof(GEfloat)),
            vertices.data(),
            GL_STATIC_DRAW);
        gl.enableVertexAttribArray(0);
        gl.vertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GEfloat), nullptr);
        gl.enableVertexAttribArray(1);
        gl.vertexAttribPointer(
            1,
            2,
            GL_FLOAT,
            GL_FALSE,
            4 * sizeof(GEfloat),
            reinterpret_cast<const void*>(2 * sizeof(GEfloat)));
        gl.bindVertexArray(0);

        std::vector<GEubyte> pixels;
        UINT imageWidth = 0;
        UINT imageHeight = 0;
        const std::filesystem::path imagePath =
            std::filesystem::path(CMAKEDEMO_RESOURCE_DIR) / L"apple-touch-icon.png";
        if (!decodePng(imagePath, pixels, imageWidth, imageHeight))
        {
            return GEfalse;
        }

        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        gl.texStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, static_cast<GLsizei>(imageWidth), static_cast<GLsizei>(imageHeight));
        gl.texSubImage2D(
            GL_TEXTURE_2D,
            0,
            0,
            0,
            static_cast<GLsizei>(imageWidth),
            static_cast<GLsizei>(imageHeight),
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            pixels.data());

        return GEtrue;
    }

    void GraphicEngine::releaseGraphicsResources()
    {
        if (window && window->window)
        {
            glfwMakeContextCurrent(window->window);
        }
        spriteRenderer.shutdown();
        if (texture != 0)
        {
            glDeleteTextures(1, &texture);
            texture = 0;
        }
        if (gl.deleteBuffers != nullptr && vertexBuffer != 0)
        {
            gl.deleteBuffers(1, &vertexBuffer);
            vertexBuffer = 0;
        }
        if (gl.deleteVertexArrays != nullptr && vertexArray != 0)
        {
            gl.deleteVertexArrays(1, &vertexArray);
            vertexArray = 0;
        }
        if (gl.deleteProgram != nullptr && shaderProgram != 0)
        {
            gl.deleteProgram(shaderProgram);
            shaderProgram = 0;
        }
    }

    void GraphicEngine::update(float dt)
    {
        (void)dt;
    }

    void GraphicEngine::render()
    {
        if (!initialized)
        {
            return;
        }

        int framebufferWidth = 0;
        int framebufferHeight = 0;
        glfwGetFramebufferSize(window->window, &framebufferWidth, &framebufferHeight);
        glViewport(0, 0, framebufferWidth, framebufferHeight);
        glClearColor(0.055f, 0.062f, 0.078f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        if (useSpritePath)
        {
            const float aspect = framebufferHeight > 0
                ? static_cast<float>(framebufferWidth) / static_cast<float>(framebufferHeight)
                : 1.0f;
            spriteRenderer.setCamera(
                { 0.0f, 0.6f, 17.5f },
                { 0.0f, 0.2f, 0.0f },
                42.0f,
                aspect,
                0.1f,
                120.0f);
            spriteRenderer.setTime(elapsedSeconds);
            spriteRenderer.draw(sprites, 0.35f);
            return;
        }

        gl.useProgram(shaderProgram);
        gl.activeTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        gl.uniform1i(gl.getUniformLocation(shaderProgram, "imageTexture"), 0);
        gl.bindVertexArray(vertexArray);
        gl.drawArrays(GL_TRIANGLE_STRIP, 0, 4);
        gl.bindVertexArray(0);
    }

    void GraphicEngine::run()
    {
        if (!initialized)
        {
            return;
        }
        const double startTime = glfwGetTime();
        while (!glfwWindowShouldClose(window->window))
        {
            if (glfwGetKey(window->window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            {
                glfwSetWindowShouldClose(window->window, GLFW_TRUE);
            }
            elapsedSeconds = static_cast<float>(glfwGetTime() - startTime);
            update(0.0f);
            render();
            glfwSwapBuffers(window->window);
            glfwPollEvents();
        }
    }

    void GraphicEngine::buildShowcaseScene()
    {
        sprites.clear();

        // 8 x 7 grid: row 0 shows the outline codes carried by iFx.z, rows 1..5 walk the
        // look bank carried by iLook.x (1..37), the tail of row 5 shows the Formas Maximas
        // (code 20 / 21 / 22), and row 6 exercises the remaining per-sprite inputs
        // (dissolve, hit flash, status tint, spectral tint, squash).
        constexpr int Columns = 8;
        constexpr int Rows = 7;
        constexpr float SpacingX = 1.75f;
        constexpr float SpacingY = 1.8f;
        constexpr float SpriteSize = 1.45f;

        auto cellRect = [](int index) -> math::Vec4
        {
            // 2 x 2 atlas: image row 0 sits at v = 1 because the upload flips the rows.
            const int cellX = index % 2;
            const int cellY = index / 2;
            const float x0 = static_cast<float>(cellX) * 0.5f;
            const float y1 = 1.0f - static_cast<float>(cellY) * 0.5f;
            return { x0, y1 - 0.5f, x0 + 0.5f, y1 };
        };

        for (int row = 0; row < Rows; ++row)
        {
            for (int column = 0; column < Columns; ++column)
            {
                SpriteInstance sprite{};
                sprite.position = {
                    (static_cast<float>(column) - (Columns - 1) * 0.5f) * SpacingX,
                    ((Rows - 1) * 0.5f - static_cast<float>(row)) * SpacingY,
                    0.0f
                };
                sprite.size = { SpriteSize, SpriteSize };
                sprite.uv = cellRect((row * Columns + column) % 4);

                int style = 0;
                int code = 0;

                if (row == 0)
                {
                    code = column;
                }
                else if (row == 5)
                {
                    style = column < 5 ? 33 + column : 0;
                    if (column == 5) code = 20; // Dinamax
                    else if (column == 6) code = 21; // Gigamax, its colour in iTint.rgb
                    else if (column == 7) code = 22; // megaevolucion
                }
                else if (row < 5)
                {
                    style = (row - 1) * Columns + column + 1;
                }

                sprite.fx = { 0.0f, 0.0f, static_cast<float>(code), 0.0f };
                sprite.tint = { 0.0f, 0.0f, 0.0f, 0.0f };
                if (code == 21 || code == 22)
                {
                    sprite.tint = { 0.90f, 0.35f, 1.0f, 0.0f };
                }
                // Each look samples its own palette row; the relief look needs rows 27..31.
                sprite.look = { static_cast<float>(style), static_cast<float>(style > 0 ? style : 1) };

                if (row == 6)
                {
                    // style 5 (rainbow) as the base so the modifiers are easy to see.
                    sprite.look = { 5.0f, 5.0f };
                    switch (column)
                    {
                    case 0: sprite.fx.y = 0.35f; break;             // dissolve, early
                    case 1: sprite.fx.y = 0.65f; break;             // dissolve, late
                    case 2: sprite.fx.x = 0.65f; break;             // hit flash
                    case 3: sprite.tint = { 1.0f, 0.25f, 0.25f, 0.8f }; break; // status tint
                    case 4: sprite.tint = { 0.0f, 0.0f, 0.0f, 1.4f }; break;   // spectral tint
                    case 5: sprite.fx.w = 0.7f; break;               // squash wide
                    case 6: sprite.fx.w = -0.7f; break;              // squash tall
                    default:
                        sprite.fx.z = 13.4f; // tinted-species look (tintHue) with a rainbow outline
                        sprite.look = { 13.4f, 5.0f };
                        break;
                    }
                }
                else
                {
                    sprite.fx.z = static_cast<float>(code);
                }

                sprites.push_back(sprite);
            }
        }

        std::cout << "[GraphicEngine] Showcase: " << sprites.size()
                  << " sprites, " << spriteRenderer.paletteRows() << " palette rows\n";
    }

    GEbool GraphicEngine::saveFrame(const std::filesystem::path& path)
    {
        if (!initialized)
        {
            return GEfalse;
        }

        render();

        int framebufferWidth = 0;
        int framebufferHeight = 0;
        glfwGetFramebufferSize(window->window, &framebufferWidth, &framebufferHeight);
        if (framebufferWidth <= 0 || framebufferHeight <= 0)
        {
            std::cerr << "[GraphicEngine] The framebuffer has no size to read back\n";
            return GEfalse;
        }

        image::Image frame;
        frame.width = static_cast<unsigned>(framebufferWidth);
        frame.height = static_cast<unsigned>(framebufferHeight);
        frame.rgba.resize(static_cast<std::size_t>(frame.width) * frame.height * 4u);

        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadBuffer(GL_BACK);
        glReadPixels(
            0,
            0,
            framebufferWidth,
            framebufferHeight,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            frame.rgba.data());

        // glReadPixels hands back bottom-up rows; encodePng flips them back.
        if (!image::encodePng(path, frame, true))
        {
            return GEfalse;
        }
        std::cout << "[GraphicEngine] Wrote " << path.string() << '\n';
        return GEtrue;
    }

    GEuint32_t GraphicEngine::createEntity()
    {
        return 0;
    }

    void GraphicEngine::destroyEntity(GEuint32_t id)
    {
        (void)id;
    }
}
