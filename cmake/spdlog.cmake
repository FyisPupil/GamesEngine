# =============================================================================
# spdlog 1.17.0 接入脚本（本地源码，带官方 CMakeLists.txt）
#
# 用法：include("${PROJECT_SOURCE_DIR}/cmake/spdlog.cmake")
#       target_link_libraries(xxx PRIVATE spdlog::spdlog)
#
# 产出目标：spdlog（静态/头文件库）+ spdlog::spdlog
# 说明：spdlog 自带 bundled fmt，因此不需要额外安装 fmt；
#       这里把 example/tests/bench/install 全部关掉，只编库本体。
# =============================================================================

set(SPDLOG_ROOT "${PROJECT_SOURCE_DIR}/3rd/spdlog-1.17.0"
    CACHE PATH "spdlog 源码根目录（含 CMakeLists.txt）")

if(NOT EXISTS "${SPDLOG_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "spdlog: 在 '${SPDLOG_ROOT}' 下找不到 CMakeLists.txt，请检查 SPDLOG_ROOT。")
endif()

if(NOT TARGET spdlog::spdlog)
    # 必须在 add_subdirectory 之前设置，且用 FORCE 覆盖 spdlog 的默认值
    set(SPDLOG_BUILD_EXAMPLE    OFF CACHE BOOL "" FORCE)
    set(SPDLOG_BUILD_EXAMPLE_HO OFF CACHE BOOL "" FORCE)
    set(SPDLOG_BUILD_TESTS      OFF CACHE BOOL "" FORCE)
    set(SPDLOG_BUILD_TESTS_HO   OFF CACHE BOOL "" FORCE)
    set(SPDLOG_BUILD_BENCH      OFF CACHE BOOL "" FORCE)
    set(SPDLOG_INSTALL          OFF CACHE BOOL "" FORCE)
    # 用 spdlog 自带的 bundled fmt，保持零外部依赖
    set(SPDLOG_FMT_EXTERNAL     OFF CACHE BOOL "" FORCE)
    set(SPDLOG_USE_STD_FORMAT   OFF CACHE BOOL "" FORCE)

    add_subdirectory("${SPDLOG_ROOT}" "${CMAKE_BINARY_DIR}/_deps/spdlog" EXCLUDE_FROM_ALL)

    if(TARGET spdlog)
        set_target_properties(spdlog PROPERTIES FOLDER "3rdparty")
    endif()
endif()

message(STATUS "spdlog root : ${SPDLOG_ROOT}")
message(STATUS "spdlog ver  : 1.17.0 (bundled fmt)")
