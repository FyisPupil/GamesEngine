# =============================================================================
# GamesEngine —— 顶层构建（阶段 01：工程骨架）
#
# 目录约定
#   Engine/   引擎静态库 GamesEngine::Engine，公共头文件在 Engine/Include/GamesEngine/
#   Sandbox/  示例程序可执行文件，只允许依赖 Engine 的公共接口
#   旧代码    main.cpp / Vulkan_main.cpp / src/ / includes/ 作为学习参考保留，
#             由 GRE_BUILD_LEGACY_DEMO 控制是否参与构建（默认 ON，行为不变）
#
# 依赖统一走 vcpkg（classic 模式）。vcpkg.json 已写好，切换到 manifest 模式
# 只需联网执行 vcpkg install 并去掉下面的 VCPKG_MANIFEST_MODE=OFF。
# =============================================================================
cmake_minimum_required(VERSION 3.25)

project(GamesEngine VERSION 0.1.0 LANGUAGES CXX)

# ---- 语言标准 ----
# 计划文档写的是 C++17，但 EnTT 4.0（vcpkg 当前版本）的导出目标带
# INTERFACE_COMPILE_FEATURES=cxx_std_20，会让链接它的目标自动升到 C++20。
# 与其让标准在依赖之间隐式漂移，不如在工程层显式统一到 C++20。
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/MP)          # 多进程编译
    add_compile_definitions(NOMINMAX) # 防止 windows.h 的 min/max 宏污染 STL
endif()

option(GRE_BUILD_SANDBOX     "构建 Sandbox 示例程序" ON)
option(GRE_BUILD_TESTS       "构建单元测试（需要 3rd/googletest）" ON)
option(GRE_BUILD_LEGACY_DEMO "构建旧的 CMakeDemo（过渡期参考资料，可关闭）" ON)

message(STATUS "=====================================")
message(STATUS "GamesEngine  : ${PROJECT_VERSION}")
message(STATUS "C++ 标准     : ${CMAKE_CXX_STANDARD}")
message(STATUS "构建类型     : ${CMAKE_BUILD_TYPE}${CMAKE_CONFIGURATION_TYPES}")
message(STATUS "Sandbox      : ${GRE_BUILD_SANDBOX}")
message(STATUS "Legacy Demo  : ${GRE_BUILD_LEGACY_DEMO}")
message(STATUS "=====================================")

add_subdirectory(Engine)
add_subdirectory(Backends/OpenGL)

if(GRE_BUILD_SANDBOX)
    add_subdirectory(Sandbox)
endif()

if(GRE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(Tests)
endif()

# =============================================================================
# 旧 CMakeDemo（过渡期保留）：OpenGL Sprite + Vulkan 教程代码
# 下面整块保持原有行为，等阶段 06/11 把内容迁到 Backends/ 后可整体删除。
# =============================================================================
if(GRE_BUILD_LEGACY_DEMO)

    set(VULKAN_SDK "C:/VulkanSDK/1.4.363.1" CACHE PATH "Vulkan SDK Path")
    set(ENV{VULKAN_SDK} "C:/VulkanSDK/1.4.363.1")
    set(GLM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/3rd/glm)

    # ---- 必须放在着色器规则之前：下面 add_custom_command 要用 Vulkan_GLSLC_EXECUTABLE ----
    find_package(Vulkan REQUIRED COMPONENTS glslc)
    if(NOT Vulkan_FOUND)
        message(FATAL_ERROR "Vulkan not found!")
    endif()
    if(NOT Vulkan_GLSLC_EXECUTABLE)
        find_program(Vulkan_GLSLC_EXECUTABLE NAMES glslc
            HINTS "${VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/Bin")
    endif()
    if(NOT Vulkan_GLSLC_EXECUTABLE)
        message(FATAL_ERROR "glslc 未找到：请安装 Vulkan SDK 或设置 VULKAN_SDK 环境变量")
    endif()
    message(STATUS "glslc: ${Vulkan_GLSLC_EXECUTABLE}")

    #离线编译spv
    set(SHADER_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.frag
    )
    # ---- 输出目录：放在 build 下，保持源码目录干净 ----
    set(SHADER_OUTPUT_DIR ${CMAKE_BINARY_DIR}/shaders)
    file(MAKE_DIRECTORY ${SHADER_OUTPUT_DIR})
    # ---- 为每个着色器生成编译规则 ----
    set(COMPILED_SHADERS "")
    message(STATUS "glslc path: ${Vulkan_GLSLC_EXECUTABLE}")
    foreach(SHADER ${SHADER_SOURCES})
        get_filename_component(SHADER_NAME ${SHADER} NAME_WE)
        get_filename_component(SHADER_EXT  ${SHADER} EXT)

        if(SHADER_EXT STREQUAL ".vert")
            set(OUTPUT_NAME "${SHADER_NAME}VS.spv")
        elseif(SHADER_EXT STREQUAL ".frag")
            set(OUTPUT_NAME "${SHADER_NAME}FS.spv")
        else()
            set(OUTPUT_NAME "${SHADER_NAME}${SHADER_EXT}.spv")
        endif()

        set(OUTPUT_FILE ${SHADER_OUTPUT_DIR}/${OUTPUT_NAME})

        message(STATUS "SHADER 源文件      : ${SHADER}")
        message(STATUS "SHADER 输出文件    : ${OUTPUT_FILE}")
        message(STATUS "SHADER glslc 路径  : ${Vulkan_GLSLC_EXECUTABLE}")

        add_custom_command(
            OUTPUT  "${OUTPUT_FILE}"
            # glslc 一次只接受一个输入文件；参数全部加引号防止路径含空格
            COMMAND "${Vulkan_GLSLC_EXECUTABLE}" "${SHADER}" -o "${OUTPUT_FILE}"
            MAIN_DEPENDENCY "${SHADER}"
            COMMENT "Compiling shader: ${SHADER_NAME}${SHADER_EXT} -> ${OUTPUT_NAME}"
            VERBATIM
        )
        list(APPEND COMPILED_SHADERS ${OUTPUT_FILE})
    endforeach()

    message(STATUS "COMPILED_SHADERS = ${COMPILED_SHADERS}")
    # ---- 伪目标，供主程序依赖 ----
    add_custom_target(CompileShaders ALL DEPENDS ${COMPILED_SHADERS})

    set(INCLUDES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/includes")
    find_package(OpenGL REQUIRED)
    if(NOT OpenGL_FOUND)
        message(FATAL_ERROR "OpenGL not found!")
    endif()
    find_package(flecs CONFIG REQUIRED)
    if(NOT flecs_FOUND)
        message(FATAL_ERROR "flecs not found!")
    endif()
    find_package(glfw3 CONFIG REQUIRED)
    if(NOT glfw3_FOUND)
        message(FATAL_ERROR "glfw3 not found!")
    endif()

    # 接入本地第三方库 imgui 1.93.1（3rd/imgui-1.93.1）
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/imgui.cmake")

    get_target_property(GLFW_INC glfw INTERFACE_INCLUDE_DIRECTORIES)
    get_target_property(FLECS_INC flecs::flecs INTERFACE_INCLUDE_DIRECTORIES)
    get_target_property(OGL_INC OpenGL::GL INTERFACE_INCLUDE_DIRECTORIES)
    get_target_property(IMGUI_INC imgui INTERFACE_INCLUDE_DIRECTORIES)

    message(STATUS "=====================================")
    message(STATUS "OpenGL include: ${OGL_INC}")
    message(STATUS "flecs include: ${FLECS_INC}")
    message(STATUS "GLFW include: ${GLFW_INC}")
    message(STATUS "imgui include: ${IMGUI_INC}")
    message(STATUS "=====================================")

    # 自动收集 src 目录下的所有 .c/.cpp/.h/.hpp 文件
    file(GLOB_RECURSE SRC_FILES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp"
    )

    set(PROJECT_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/Vulkan_main.cpp"
        ${SRC_FILES}
    )

    add_executable(CMakeDemo ${PROJECT_SOURCES})
    add_dependencies(CMakeDemo CompileShaders)

    target_include_directories(CMakeDemo PRIVATE
        ${INCLUDES_DIR}
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${GLM_DIR}
    )

    target_compile_definitions(CMakeDemo PRIVATE
        CMAKEDEMO_RESOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Resource"
    )

    # 旧代码原来按 C++20 编译，这里保留，避免迁移期引入意外差异
    set_target_properties(CMakeDemo PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)

    # 源码是 UTF-8（含中文注释与着色器里的非 ASCII 字符）：不加这个选项，MSVC 会按系统
    # 代码页 936 解析，把注释尾字节当成续行符，直接编译失败。
    if(MSVC)
        target_compile_options(CMakeDemo PRIVATE /utf-8)
    endif()

    # ✅ 标准现代CMake链接方式（核心修复）
    target_link_libraries(CMakeDemo PRIVATE
        OpenGL::GL
        flecs::flecs
        glfw
        imgui::imgui          # imgui 1.93.1（core + glfw + opengl3 后端）
        ole32
        Vulkan::Vulkan
        windowscodecs
    )

    # ---- 把 spv 输出路径传给 C++ ----
    target_compile_definitions(CMakeDemo PRIVATE
        SHADER_OUTPUT_DIR="${SHADER_OUTPUT_DIR}"
    )

endif()
