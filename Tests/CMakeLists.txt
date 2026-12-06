# =============================================================================
# EngineTests：Core 层单元测试
# 运行：ctest --test-dir build -C Debug --output-on-failure
#      或直接跑 build/Tests/Debug/EngineTests.exe
# =============================================================================
include("${PROJECT_SOURCE_DIR}/cmake/googletest.cmake")

add_executable(EngineTests
    Core/EventTests.cpp
    Core/TimerTests.cpp
    Core/LayerStackTests.cpp
    Core/FileSystemTests.cpp
    Core/MemoryTests.cpp
    Core/ThreadPoolTests.cpp
    Render/CameraTests.cpp
    Render/CameraControllerTests.cpp
    Render/CubeGeometryTests.cpp
    ECS/ECSTests.cpp
    Scene/SceneTests.cpp
    Scene/SceneSerializerTests.cpp
    RHI/OpenGLOffscreenTests.cpp
    Renderer/RendererTests.cpp
    Renderer/LightDataTests.cpp
    Renderer/MaterialKeyTests.cpp
)

target_link_libraries(EngineTests PRIVATE
    GamesEngine::Engine
    OpenGLBackend::OpenGLBackend
    GTest::gtest
    GTest::gtest_main
)

if(MSVC)
    target_compile_options(EngineTests PRIVATE /utf-8 /W4 /permissive-)
endif()

set_target_properties(EngineTests PROPERTIES FOLDER "Tests")

include(GoogleTest)
gtest_discover_tests(EngineTests
    DISCOVERY_TIMEOUT 60
    PROPERTIES LABELS "core"
)
