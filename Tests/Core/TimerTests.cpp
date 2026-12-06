#include <gtest/gtest.h>

#include <chrono>
#include <thread>

#include "GamesEngine/Core/Timer.h"

TEST(TimerTests, TickAdvancesFrameCount)
{
    ge::Timer timer;
    EXPECT_EQ(timer.GetFrameCount(), 0u);

    timer.Tick();
    timer.Tick();
    EXPECT_EQ(timer.GetFrameCount(), 2u);
}

TEST(TimerTests, DeltaTimeIsNonNegative)
{
    ge::Timer timer;
    for (int i = 0; i < 10; ++i)
    {
        timer.Tick();
        EXPECT_GE(timer.GetDeltaTime(), 0.0f);
    }
}

TEST(TimerTests, ElapsedTimeGrowsAndDeltaReflectsSleep)
{
    ge::Timer timer;
    timer.Tick();

    const float before = timer.GetElapsedTime();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    timer.Tick();

    EXPECT_GE(timer.GetElapsedTime(), before);
    // Windows 定时器精度约 1~15ms，这里只要求「至少接近 20ms 的一半」
    EXPECT_GE(timer.GetDeltaTime(), 0.010f);

    if (timer.GetDeltaTime() > 0.0f)
    {
        EXPECT_GT(timer.GetFPS(), 0.0f);
    }
}
