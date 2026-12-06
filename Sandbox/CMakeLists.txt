# =============================================================================
# Sandbox 示例程序
# 只允许依赖 Engine 公共接口（GamesEngine::Engine），不得直接使用 GLFW/GL。
# =============================================================================
add_executable(Sandbox
    main.cpp
    SandboxLayer.cpp
)

target_link_libraries(Sandbox PRIVATE
    GamesEngine::Engine
    OpenGLBackend::OpenGLBackend
)

if(MSVC)
    target_compile_options(Sandbox PRIVATE /utf-8 /W4 /permissive-)
endif()

set_target_properties(Sandbox PROPERTIES FOLDER "Sandbox")
