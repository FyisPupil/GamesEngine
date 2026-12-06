# =============================================================================
# Engine 静态库
#
# 依赖原则（计划第 6 节）：
#   Core / Platform 只允许依赖 STL + GLFW，禁止依赖 Renderer / 任何图形 API。
#   所以这里只链接 glfw，不链接 OpenGL / Vulkan / flecs / imgui。
# =============================================================================
find_package(glfw3 CONFIG REQUIRED)
find_package(EnTT CONFIG REQUIRED)            # ECS（vcpkg）
find_package(nlohmann_json CONFIG REQUIRED)   # 场景序列化（vcpkg）

# spdlog / glm 走本地源码（3rd/），不依赖 vcpkg
include("${PROJECT_SOURCE_DIR}/cmake/spdlog.cmake")
include("${PROJECT_SOURCE_DIR}/cmake/glm.cmake")

set(ENGINE_SOURCES
    Source/Core/Application.cpp
    Source/Core/FileSystem.cpp
    Source/Core/Layer.cpp
    Source/Core/LayerStack.cpp
    Source/Core/Log.cpp
    Source/Core/Memory/LinearAllocator.cpp
    Source/Core/Thread/ThreadPool.cpp
    Source/Core/Timer.cpp
    Source/Platform/Input.cpp
    Source/Platform/Window.cpp
    Source/Platform/GLFW/GLFWWindow.cpp
    Source/RHI/BackendFactory.cpp
    Source/Render/Camera/Camera.cpp
    Source/Render/Camera/CameraController.cpp
    Source/Render/Geometry/CubeGeometry.cpp
    Source/Renderer/RenderQueue.cpp
    Source/Renderer/Renderer.cpp
    Source/Renderer/LightData.cpp
    Source/Renderer/MaterialKey.cpp
    Source/Scene/Scene.cpp
    Source/Scene/SceneManager.cpp
    Source/Scene/SceneSerializer.cpp
    Source/Scene/Systems/CameraSystem.cpp
    Source/Scene/Systems/MovementSystem.cpp
    Source/Scene/Systems/TransformSystem.cpp
)

add_library(GamesEngine STATIC ${ENGINE_SOURCES})
add_library(GamesEngine::Engine ALIAS GamesEngine)

# 公共头：Engine/Include/GamesEngine/xxx.h，使用方写 #include <GamesEngine/Core/Log.h>
target_include_directories(GamesEngine PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
    $<INSTALL_INTERFACE:include>
)

# 私有头（后端实现细节）不对外暴露
target_include_directories(GamesEngine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

target_compile_features(GamesEngine PUBLIC cxx_std_20)
# spdlog 是 PUBLIC：Log.h 直接包含 <spdlog/spdlog.h>，使用方也需要它的头文件
# glm 是 PUBLIC：Camera.h 等公共头暴露 glm::mat4 / glm::vec3
# EnTT 是 PUBLIC：Registry.h 里直接使用 entt::registry / entt::entity
# nlohmann_json 是 PRIVATE：只在 SceneSerializer.cpp 内部使用
target_link_libraries(GamesEngine
    PUBLIC glfw spdlog::spdlog glm::glm EnTT::EnTT
    PRIVATE nlohmann_json::nlohmann_json
)

# 预编译头：Engine 里所有 TU 都会用到这些
target_precompile_headers(GamesEngine PRIVATE
    <algorithm>
    <chrono>
    <cstdint>
    <functional>
    <memory>
    <sstream>
    <string>
    <utility>
    <vector>
)

if(MSVC)
    target_compile_options(GamesEngine PRIVATE /utf-8 /W4 /permissive-)
    target_compile_definitions(GamesEngine PUBLIC _CRT_SECURE_NO_WARNINGS)
endif()

set_target_properties(GamesEngine PROPERTIES
    FOLDER "Engine"
    OUTPUT_NAME "GamesEngine"
)
