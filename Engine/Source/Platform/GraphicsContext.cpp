#include "GamesEngine/Platform/GraphicsContext.h"

// 不让 GLFW 引入系统的 <GL/gl.h>：它会定义 GL_VERSION 等宏，和 gl:: 里的常量打架
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "GamesEngine/Core/Log.h"
#include "Platform/GL/GLLoader.h"

namespace ge
{
    namespace
    {
        GraphicsContextInfo s_Info;
        bool s_Initialized = false;

        std::string QueryString(gl::GLenum name)
        {
            if (gl::GetString == nullptr)
            {
                return {};
            }
            const auto* value = reinterpret_cast<const char*>(gl::GetString(name));
            return value != nullptr ? std::string(value) : std::string();
        }
    }

    bool GraphicsContext::Initialize()
    {
        if (s_Initialized)
        {
            return true;
        }

        // glfwGetProcAddress 在 Windows 上会回退到 opengl32.dll 的导出表，
        // 因此 GL 1.1 函数同样能拿到，不需要 wglGetProcAddress 的特判。
        if (!gl::Load(reinterpret_cast<void* (*)(const char*)>(glfwGetProcAddress)))
        {
            return false;
        }

        s_Info.Version = QueryString(gl::GL_VERSION);
        s_Info.Vendor = QueryString(gl::GL_VENDOR);
        s_Info.Renderer = QueryString(gl::GL_RENDERER);
        s_Info.ShadingLanguageVersion = QueryString(gl::GL_SHADING_LANGUAGE_VERSION);

        s_Initialized = true;

        GE_CORE_INFO("OpenGL 版本  : {0}", s_Info.Version);
        GE_CORE_INFO("OpenGL 厂商  : {0}", s_Info.Vendor);
        GE_CORE_INFO("渲染器       : {0}", s_Info.Renderer);
        GE_CORE_INFO("GLSL 版本    : {0}", s_Info.ShadingLanguageVersion);

        return true;
    }

    void GraphicsContext::Shutdown()
    {
        s_Initialized = false;
        s_Info = GraphicsContextInfo{};
    }

    bool GraphicsContext::IsInitialized()
    {
        return s_Initialized;
    }

    const GraphicsContextInfo& GraphicsContext::GetInfo()
    {
        return s_Info;
    }
}
