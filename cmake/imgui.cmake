# =============================================================================
# imgui 1.93.1 接入脚本（本地 third-party 源码，官方仓库不带 CMakeLists.txt）
#
# 用法：在根 CMakeLists.txt 里 find_package(glfw3/OpenGL) 之后：
#     include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/imgui.cmake")
#     target_link_libraries(你的目标 PRIVATE imgui::imgui)
#
# 产出目标：
#   imgui         STATIC 库（core + glfw/opengl3 后端）
#   imgui::imgui  ALIAS，供 target_link_libraries 使用
#
# 依赖：PUBLIC 链接 glfw 与 OpenGL::GL —— 因为 imgui_impl_glfw.cpp 需要
#       <GLFW/glfw3.h>，使用方也需要这两个头文件路径，所以必须是 PUBLIC。
#       （imgui_impl_opengl3.cpp 自带 imgui_impl_opengl3_loader.h，不再需要
#        glad/glew/gl3w，也不会和项目里 glfwGetProcAddress 的加载方式冲突。）
# =============================================================================

# 源码根目录（可在 CMake 缓存里改，便于以后升级到 1.9x 其它版本）
set(IMGUI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/3rd/imgui-1.93.1"
    CACHE PATH "imgui 源码根目录（含 imgui.cpp 与 backends/）")

if(NOT EXISTS "${IMGUI_ROOT}/imgui.cpp")
    message(FATAL_ERROR "imgui: 在 '${IMGUI_ROOT}' 下找不到 imgui.cpp，请检查 IMGUI_ROOT。")
endif()

# 是否编译 imgui_demo.cpp（ImGui::ShowDemoWindow 依赖它）
option(IMGUI_ENABLE_DEMO "编译 imgui_demo.cpp（ShowDemoWindow 需要）" ON)

# 是否默认定义 IMGUI_DEFINE_MATH_OPERATORS，让 ImVec2 支持 + - * 等运算符
option(IMGUI_MATH_OPERATORS "为 imgui 使用方定义 IMGUI_DEFINE_MATH_OPERATORS" OFF)

# -----------------------------------------------------------------------------
# 依赖目标解析：兼容不同 glfw 包的导出名
# -----------------------------------------------------------------------------
if(NOT TARGET glfw AND NOT TARGET glfw3::glfw AND NOT TARGET glfw3)
    find_package(glfw3 CONFIG REQUIRED)
endif()

if(TARGET glfw)
    set(_imgui_glfw_target glfw)
elseif(TARGET glfw3::glfw)
    set(_imgui_glfw_target glfw3::glfw)
elseif(TARGET glfw3)
    set(_imgui_glfw_target glfw3)
else()
    message(FATAL_ERROR "imgui: 找不到 glfw 目标，请先 find_package(glfw3 CONFIG REQUIRED)。")
endif()

if(NOT TARGET OpenGL::GL)
    find_package(OpenGL REQUIRED)
endif()

# -----------------------------------------------------------------------------
# 源文件：imgui 核心（必须全带上，1.93 起拆分为 5 个 .cpp）
# -----------------------------------------------------------------------------
set(IMGUI_CORE_SOURCES
    "${IMGUI_ROOT}/imgui.cpp"
    "${IMGUI_ROOT}/imgui_draw.cpp"
    "${IMGUI_ROOT}/imgui_tables.cpp"
    "${IMGUI_ROOT}/imgui_widgets.cpp"
)

if(IMGUI_ENABLE_DEMO)
    list(APPEND IMGUI_CORE_SOURCES "${IMGUI_ROOT}/imgui_demo.cpp")
endif()

# -----------------------------------------------------------------------------
# 后端：本项目用 GLFW 窗口 + OpenGL 4.2 core profile，
# 所以只要 glfw（平台层）和 opengl3（渲染层）两个后端。
# 若以后改用 Vulkan，换成 backends/imgui_impl_vulkan.cpp 即可。
# -----------------------------------------------------------------------------
set(IMGUI_BACKEND_SOURCES
    "${IMGUI_ROOT}/backends/imgui_impl_glfw.cpp"
    "${IMGUI_ROOT}/backends/imgui_impl_opengl3.cpp"
)

add_library(imgui STATIC ${IMGUI_CORE_SOURCES} ${IMGUI_BACKEND_SOURCES})
add_library(imgui::imgui ALIAS imgui)

# 头文件路径：imgui.h 在根目录，imgui_impl_*.h 在 backends/
target_include_directories(imgui PUBLIC
    "${IMGUI_ROOT}"
    "${IMGUI_ROOT}/backends"
)

# 被 imgui 库本身编译时需要，但对使用方是私有的
target_compile_features(imgui PUBLIC cxx_std_11)

if(IMGUI_MATH_OPERATORS)
    target_compile_definitions(imgui PUBLIC IMGUI_DEFINE_MATH_OPERATORS)
endif()

target_link_libraries(imgui PUBLIC
    ${_imgui_glfw_target}
    OpenGL::GL
)

# 源码是 UTF-8（含非 ASCII 字符）；MSVC 默认按 936 代码页解析会出问题
if(MSVC)
    target_compile_options(imgui PRIVATE /utf-8)
    # imgui 官方源码在 /W4 下有噪音，保持 /W3
    target_compile_options(imgui PRIVATE /W3)
endif()

# 把静态库输出到统一目录，避免散落在各配置子目录里
set_target_properties(imgui PROPERTIES
    FOLDER "3rdparty"
    OUTPUT_NAME "imgui"
)

get_target_property(_imgui_inc imgui INTERFACE_INCLUDE_DIRECTORIES)
message(STATUS "=====================================")
message(STATUS "imgui root    : ${IMGUI_ROOT}")
message(STATUS "imgui version : 1.93.1")
message(STATUS "imgui include : ${_imgui_inc}")
message(STATUS "imgui backend : glfw + opengl3")
message(STATUS "imgui glfw    : ${_imgui_glfw_target}")
message(STATUS "imgui demo    : ${IMGUI_ENABLE_DEMO}")
message(STATUS "=====================================")
