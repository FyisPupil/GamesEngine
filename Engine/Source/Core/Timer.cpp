#include "GamesEngine/Core/Timer.h"

namespace ge
{
    Timer::Timer()
    {
        m_StartTime = std::chrono::steady_clock::now();
        m_LastTime = m_StartTime;
    }

    void Timer::Tick()
    {
        const auto now = std::chrono::steady_clock::now();

        const std::chrono::duration<float> delta = now - m_LastTime;
        m_DeltaTime = delta.count();

        const std::chrono::duration<float> elapsed = now - m_StartTime;
        m_ElapsedTime = elapsed.count();

        if (m_DeltaTime > 1.0e-6f)
        {
            m_FPS = 1.0f / m_DeltaTime;
        }

        m_LastTime = now;
        ++m_FrameCount;
    }
}
