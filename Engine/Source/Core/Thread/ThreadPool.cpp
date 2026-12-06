#include "GamesEngine/Core/Thread/ThreadPool.h"

#include <algorithm>

namespace ge
{
    ThreadPool::ThreadPool(std::size_t threadCount)
    {
        if (threadCount == 0)
        {
            threadCount = static_cast<std::size_t>(std::thread::hardware_concurrency());
        }
        if (threadCount == 0)
        {
            threadCount = 1;
        }

        // 不让线程数超过 CPU 核心数两倍，避免过度订阅
        const std::size_t upperBound = static_cast<std::size_t>(std::max(1u, std::thread::hardware_concurrency() * 2));
        m_ThreadCount = std::min(threadCount, upperBound);

        m_Workers.reserve(m_ThreadCount);
        for (std::size_t i = 0; i < m_ThreadCount; ++i)
        {
            m_Workers.emplace_back([this]() { WorkerLoop(); });
        }
    }

    ThreadPool::~ThreadPool()
    {
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            m_Stopping = true;
        }
        m_Condition.notify_all();

        for (std::thread& worker : m_Workers)
        {
            if (worker.joinable())
            {
                worker.join();
            }
        }
        m_Workers.clear();
    }

    void ThreadPool::WorkerLoop()
    {
        for (;;)
        {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lock(m_Mutex);
                m_Condition.wait(lock, [this]() { return m_Stopping || !m_Tasks.empty(); });

                // 已请求停止且队列为空 -> 退出
                if (m_Tasks.empty())
                {
                    return;
                }

                task = std::move(m_Tasks.front());
                m_Tasks.pop();
            }

            task();
        }
    }
}
