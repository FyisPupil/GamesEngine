# =============================================================================
# GoogleTest 1.18.0 接入脚本（本地源码，带官方 CMakeLists.txt）
#
# 用法：include("${PROJECT_SOURCE_DIR}/cmake/googletest.cmake")
#       target_link_libraries(your_tests PRIVATE GTest::gtest GTest::gtest_main)
#
# 只编 gtest，不编 gmock；不安装、不生成 CTest 之外的产物。
# =============================================================================

set(GOOGLETEST_ROOT "${PROJECT_SOURCE_DIR}/3rd/googletest"
    CACHE PATH "GoogleTest 源码根目录（含 CMakeLists.txt）")

if(NOT EXISTS "${GOOGLETEST_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "googletest: 在 '${GOOGLETEST_ROOT}' 下找不到 CMakeLists.txt。")
endif()

if(NOT TARGET GTest::gtest)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    # MSVC 下必须与引擎用同一套 CRT（默认 /MD 动态），否则链接期会报 LNK4098
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

    add_subdirectory("${GOOGLETEST_ROOT}" "${CMAKE_BINARY_DIR}/_deps/googletest" EXCLUDE_FROM_ALL)
endif()

message(STATUS "googletest root : ${GOOGLETEST_ROOT}")
message(STATUS "googletest ver  : 1.18.0 (gtest only)")
