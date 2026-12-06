#include "GamesEngine/Core/Log.h"

#include <filesystem>
#include <vector>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace ge
{
    namespace
    {
        std::shared_ptr<spdlog::logger> s_CoreLogger;
        std::shared_ptr<spdlog::logger> s_ClientLogger;
        bool s_Initialized = false;

        std::shared_ptr<spdlog::logger> MakeLogger(const std::string& name)
        {
            const std::string pattern = "%^[%T.%e] [%n] [%l]%$ %v";

            std::vector<spdlog::sink_ptr> sinks;
            sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());

            // 日志文件：顺手写一份，崩溃时好回溯；失败不影响程序运行
            try
            {
                std::filesystem::create_directories("logs");
                sinks.push_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>("logs/engine.log", false));
            }
            catch (const std::exception&)
            {
                // 目录不可写时只保留控制台输出
            }

            auto logger = std::make_shared<spdlog::logger>(name, sinks.begin(), sinks.end());
            logger->set_pattern(pattern);
            logger->set_level(spdlog::level::trace);
            logger->flush_on(spdlog::level::warn);
            spdlog::register_logger(logger);
            return logger;
        }
    }

    void Log::Init(const std::string& name)
    {
        if (s_Initialized)
        {
            return;
        }

#if defined(_WIN32)
        // 日志是 UTF-8：把控制台代码页切到 65001，否则中文在 GBK(936) 控制台全是乱码
        if (::GetConsoleWindow() != nullptr)
        {
            ::SetConsoleOutputCP(CP_UTF8);
        }
#endif

        s_CoreLogger = MakeLogger(name);
        s_ClientLogger = MakeLogger("App");
        s_Initialized = true;

        GE_CORE_INFO("Logger 初始化完成（spdlog {0}.{1}.{2}）",
                     SPDLOG_VER_MAJOR, SPDLOG_VER_MINOR, SPDLOG_VER_PATCH);
    }

    void Log::Shutdown()
    {
        if (!s_Initialized)
        {
            return;
        }
        s_ClientLogger.reset();
        s_CoreLogger.reset();
        spdlog::shutdown();
        s_Initialized = false;
    }

    std::shared_ptr<spdlog::logger>& Log::GetCoreLogger()
    {
        // 未显式 Init 时也能用（比如静态初始化阶段打日志）
        if (!s_CoreLogger)
        {
            s_CoreLogger = spdlog::default_logger();
        }
        return s_CoreLogger;
    }

    std::shared_ptr<spdlog::logger>& Log::GetClientLogger()
    {
        if (!s_ClientLogger)
        {
            s_ClientLogger = spdlog::default_logger();
        }
        return s_ClientLogger;
    }
}
