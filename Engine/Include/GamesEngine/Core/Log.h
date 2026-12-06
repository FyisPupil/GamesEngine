#pragma once
// =============================================================================
// 日志：对 spdlog 的薄封装（计划第 2 节技术选型：spdlog）
// 引擎日志用 GE_CORE_*，Sandbox/游戏侧日志用 GE_*。
// 以后若要换实现，只改本文件的宏和 Log.cpp。
// =============================================================================
#include <memory>
#include <string>

#include <spdlog/spdlog.h>

namespace ge
{
    class Log
    {
    public:
        // 幂等：重复调用不会重复创建 logger
        static void Init(const std::string& name = "GamesEngine");
        static void Shutdown();

        static std::shared_ptr<spdlog::logger>& GetCoreLogger();
        static std::shared_ptr<spdlog::logger>& GetClientLogger();
    };
}

#define GE_CORE_TRACE(...)    ::ge::Log::GetCoreLogger()->trace(__VA_ARGS__)
#define GE_CORE_INFO(...)     ::ge::Log::GetCoreLogger()->info(__VA_ARGS__)
#define GE_CORE_WARN(...)     ::ge::Log::GetCoreLogger()->warn(__VA_ARGS__)
#define GE_CORE_ERROR(...)    ::ge::Log::GetCoreLogger()->error(__VA_ARGS__)
#define GE_CORE_CRITICAL(...) ::ge::Log::GetCoreLogger()->critical(__VA_ARGS__)

#define GE_TRACE(...)         ::ge::Log::GetClientLogger()->trace(__VA_ARGS__)
#define GE_INFO(...)          ::ge::Log::GetClientLogger()->info(__VA_ARGS__)
#define GE_WARN(...)          ::ge::Log::GetClientLogger()->warn(__VA_ARGS__)
#define GE_ERROR(...)         ::ge::Log::GetClientLogger()->error(__VA_ARGS__)
#define GE_CRITICAL(...)      ::ge::Log::GetClientLogger()->critical(__VA_ARGS__)
