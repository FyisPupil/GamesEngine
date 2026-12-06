#pragma once
// =============================================================================
// 计时器：DeltaTime / 累积时间 / 帧率 / 帧号
// =============================================================================
#include <chrono>
#include <cstdint>

namespace ge
{
    class Timer
    {
    public:
        Timer();

        // 每帧开头调用一次
        void Tick();

        float GetDeltaTime() const { return m_DeltaTime; }
        float GetElapsedTime() const { return m_ElapsedTime; }
        float GetFPS() const { return m_FPS; }
        std::uint64_t GetFrameCount() const { return m_FrameCount; }

    private:
        std::chrono::steady_clock::time_point m_StartTime;
        std::chrono::steady_clock::time_point m_LastTime;
        float m_DeltaTime = 0.0f;
        float m_ElapsedTime = 0.0f;
        float m_FPS = 0.0f;
        std::uint64_t m_FrameCount = 0;
    };
}
