#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <numeric>
#include <thread>
#include <vector>

#include "GamesEngine/Core/Thread/ThreadPool.h"

TEST(ThreadPoolTests, ThreadCountIsAtLeastOne)
{
    ge::ThreadPool pool(4);
    EXPECT_GE(pool.GetThreadCount(), 1u);
    EXPECT_LE(pool.GetThreadCount(), 4u);
}

TEST(ThreadPoolTests, EnqueueReturnsFutureResult)
{
    ge::ThreadPool pool(2);

    auto future = pool.Enqueue([](int a, int b) { return a + b; }, 20, 22);
    EXPECT_EQ(future.get(), 42);
}

TEST(ThreadPoolTests, RunsManyTasksConcurrently)
{
    ge::ThreadPool pool(4);

    constexpr int kTaskCount = 200;
    std::vector<std::future<int>> futures;
    futures.reserve(kTaskCount);

    for (int i = 0; i < kTaskCount; ++i)
    {
        futures.push_back(pool.Enqueue([](int value) { return value * 2; }, i));
    }

    long long sum = 0;
    for (auto& future : futures)
    {
        sum += future.get();
    }

    // sum(0..199)*2
    EXPECT_EQ(sum, static_cast<long long>(kTaskCount * (kTaskCount - 1) / 2) * 2);
}

TEST(ThreadPoolTests, TasksRunOffMainThread)
{
    ge::ThreadPool pool(2);
    const auto mainThreadId = std::this_thread::get_id();

    auto future = pool.Enqueue([mainThreadId]() { return std::this_thread::get_id() != mainThreadId; });
    EXPECT_TRUE(future.get());
}

TEST(ThreadPoolTests, DestructorWaitsForQueuedTasks)
{
    std::atomic<int> completed{0};
    {
        ge::ThreadPool pool(2);
        for (int i = 0; i < 100; ++i)
        {
            pool.Enqueue([&completed]() {
                std::this_thread::sleep_for(std::chrono::microseconds(50));
                completed.fetch_add(1, std::memory_order_relaxed);
            });
        }
    }
    // 析构应保证所有任务完成
    EXPECT_EQ(completed.load(), 100);
}
