# =============================================================================
# GLM 1.1.0 接入脚本（本地源码，带官方 CMakeLists.txt）
#
# 用法：include("${PROJECT_SOURCE_DIR}/cmake/glm.cmake")
#       target_link_libraries(xxx PUBLIC glm::glm)
#
# 关掉动态库、测试和安装，只保留 header-only 的 glm::glm。
# =============================================================================

set(GLM_ROOT "${PROJECT_SOURCE_DIR}/3rd/glm"
    CACHE PATH "GLM 源码根目录（含 CMakeLists.txt）")

if(NOT EXISTS "${GLM_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "glm: 在 '${GLM_ROOT}' 下找不到 CMakeLists.txt。")
endif()

if(NOT TARGET glm::glm)
    set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
    set(GLM_BUILD_TESTS   OFF CACHE BOOL "" FORCE)
    set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)

    add_subdirectory("${GLM_ROOT}" "${CMAKE_BINARY_DIR}/_deps/glm" EXCLUDE_FROM_ALL)
endif()

message(STATUS "glm root : ${GLM_ROOT}")
message(STATUS "glm ver  : 1.1.0 (header-only)")
