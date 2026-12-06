#pragma once
// =============================================================================
// 断言：只在 Debug 生效，Release 下完全编译掉
// =============================================================================
#include "GamesEngine/Core/Log.h"

#if defined(_MSC_VER)
#define GE_DEBUG_BREAK() __debugbreak()
#elif defined(__GNUC__) || defined(__clang__)
#include <csignal>
#define GE_DEBUG_BREAK() std::raise(SIGTRAP)
#else
#define GE_DEBUG_BREAK() ((void)0)
#endif

#if defined(GRE_DEBUG) || defined(_DEBUG)
#define GE_CORE_ASSERT(condition)                                                       \
    do                                                                                  \
    {                                                                                   \
        if (!(condition))                                                               \
        {                                                                               \
            GE_CORE_CRITICAL("Assertion failed: {0} ({1}:{2})", #condition, __FILE__, __LINE__); \
            GE_DEBUG_BREAK();                                                           \
        }                                                                               \
    } while (false)
#else
#define GE_CORE_ASSERT(condition) ((void)0)
#endif
