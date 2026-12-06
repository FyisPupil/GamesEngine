#include "Platform/GL/GLLoader.h"

#include "GamesEngine/Core/Log.h"

namespace ge::gl
{
#define GE_GL_DEFINE_PTR(ret, name, params) PFN_##name name = nullptr;
    GE_GL_FUNCTION_LIST(GE_GL_DEFINE_PTR)
#undef GE_GL_DEFINE_PTR

    namespace
    {
        bool s_Loaded = false;
        std::size_t s_LoadedCount = 0;
        std::size_t s_FunctionCount = 0;
    }

    bool Load(void* (*getProcAddress)(const char*))
    {
        if (getProcAddress == nullptr)
        {
            GE_CORE_ERROR("GLLoader: getProcAddress 为空");
            return false;
        }

        s_LoadedCount = 0;
        s_FunctionCount = 0;

#define GE_GL_RESOLVE(ret, name, params)                                                   \
    ++s_FunctionCount;                                                                     \
    name = reinterpret_cast<PFN_##name>(getProcAddress("gl" #name));                       \
    if (name != nullptr)                                                                   \
    {                                                                                      \
        ++s_LoadedCount;                                                                   \
    }                                                                                      \
    else                                                                                   \
    {                                                                                      \
        GE_CORE_ERROR("GLLoader: 无法解析 gl{0}", #name);                                   \
    }
        GE_GL_FUNCTION_LIST(GE_GL_RESOLVE)
#undef GE_GL_RESOLVE

        s_Loaded = (s_LoadedCount == s_FunctionCount);
        if (s_Loaded)
        {
            GE_CORE_INFO("OpenGL 函数加载完成：{0}/{1}", s_LoadedCount, s_FunctionCount);
        }
        else
        {
            GE_CORE_ERROR("OpenGL 函数加载不完整：{0}/{1}", s_LoadedCount, s_FunctionCount);
        }
        return s_Loaded;
    }

    bool IsLoaded()
    {
        return s_Loaded;
    }

    std::size_t GetLoadedCount()
    {
        return s_LoadedCount;
    }

    std::size_t GetFunctionCount()
    {
        return s_FunctionCount;
    }
}
