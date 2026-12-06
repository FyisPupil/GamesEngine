#pragma once

#include <GLFW/glfw3.h>
#include <iostream>
#include "typedef.h"

namespace fy::platform
{
    inline bool init_glfw_and_opengl(GEfloat width, GEfloat height, const char* title, GLFWwindow** out_window, bool visible = true)
    {
        if (!glfwInit())
        {
            std::cerr << "[OpenGL] glfwInit failed\n";
            return false;
        }

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        // Hidden windows still have a real framebuffer, which is what the offscreen self-test reads back.
        glfwWindowHint(GLFW_VISIBLE, visible ? GLFW_TRUE : GLFW_FALSE);

        GLFWwindow* window = glfwCreateWindow(static_cast<int>(width), static_cast<int>(height), title, nullptr, nullptr);
        if (!window)
        {
            std::cerr << "[OpenGL] glfwCreateWindow failed\n";
            glfwTerminate();
            return false;
        }

        glfwMakeContextCurrent(window);

        const char* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
        const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));

        std::cout << "[OpenGL] Vendor: " << (vendor ? vendor : "unknown") << "\n";
        std::cout << "[OpenGL] Renderer: " << (renderer ? renderer : "unknown") << "\n";
        std::cout << "[OpenGL] Version: " << (version ? version : "unknown") << "\n";

        if (out_window != nullptr)
        {
            *out_window = window;
        }

        return true;
    }

    inline void shutdown_glfw(GLFWwindow* window)
    {
        if (window != nullptr)
        {
            glfwDestroyWindow(window);
        }
        glfwTerminate();
    }
}
