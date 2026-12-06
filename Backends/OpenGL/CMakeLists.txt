# =============================================================================
# OpenGL 后端（Backends/OpenGL）
#
# 只依赖 GamesEngine::Engine（Core/Log/Window）与 OpenGL::GL（系统库），
# 不依赖 Renderer / Scene / 游戏逻辑。RHI 接口由 Engine 提供（GamesEngine/RHI/*.h）。
# =============================================================================
find_package(OpenGL REQUIRED)

add_library(OpenGLBackend STATIC
    GLLoader.cpp
    GLBuffer.cpp
    GLShader.cpp
    GLPipeline.cpp
    GLCommandBuffer.cpp
    GLTexture.cpp
    GLSampler.cpp
    GLFramebuffer.cpp
    GLDevice.cpp
    OpenGLBackend.cpp
)

add_library(OpenGLBackend::OpenGLBackend ALIAS OpenGLBackend)

# 公共头 OpenGLBackend.h 需要能让使用方 include 到
target_include_directories(OpenGLBackend PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(OpenGLBackend
    PUBLIC GamesEngine::Engine
    PRIVATE OpenGL::GL
)

if(MSVC)
    target_compile_options(OpenGLBackend PRIVATE /utf-8 /W4 /permissive-)
endif()

set_target_properties(OpenGLBackend PROPERTIES
    FOLDER "Backends"
    OUTPUT_NAME "OpenGLBackend"
)

message(STATUS "OpenGL backend : ${CMAKE_CURRENT_SOURCE_DIR}（手写 GL loader，无 GLAD 依赖）")
