#pragma once

#include <typedef.h>
#include "platform/init.hpp"
#include <Render/SpriteRenderer.h>

#include <filesystem>
#include <memory>
#include <vector>

using namespace std;
namespace fy
{
    struct GEwindow
    {   
        GLFWwindow* window;
        GEfloat width;
        GEfloat height;
        GEstring title;
    };

    class GraphicEngine
    {

    public:

        GraphicEngine(
            GEfloat width = 800.0f,
            GEfloat height = 600.0f,
            GEstring title = "Graphic Engine",
            GEbool hiddenWindow = GEfalse);

        ~GraphicEngine();

        void update(float dt);


        void render();

        void run();

        // Sprite showcase driven by the ported shader (filled once at init).
        void buildShowcaseScene();

        // Renders one frame and writes it as a PNG. Used by the offscreen self-test.
        GEbool saveFrame(const std::filesystem::path& path);

        void setElapsedSeconds(float seconds) { elapsedSeconds = seconds; }



        GEuint32_t createEntity();


        void destroyEntity(
            GEuint32_t id);


    private:
        GEbool initialize();
        GEbool createTextureAndRectangle();
        void releaseGraphicsResources();
    private:
        std::unique_ptr<GEwindow> window;
        GEuint texture = 0;
        GEuint shaderProgram = 0;
        GEuint vertexArray = 0;
        GEuint vertexBuffer = 0;
        GEbool initialized = GEfalse;

        SpriteRenderer spriteRenderer;
        std::vector<SpriteInstance> sprites;
        GEbool useSpritePath = GEfalse;
        GEbool hidden = GEfalse;
        float elapsedSeconds = 0.0f;
    };
}
