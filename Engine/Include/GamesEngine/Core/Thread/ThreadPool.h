#pragma once
// =============================================================================
// ThreadPool：固定数量 worker 线程 + 任务队列（计划 7.1「线程基础」，也是以后
// Job System 的起点）。任务通过 std::future 取结果。
//
// 用法：
//     ge::ThreadPool pool(4);
//     auto f = pool.Enqueue([](int a, int b) { return a + b; }, 1, 2);
//     int sum = f.get();
// 析构时会等待所有已入队任务执行完毕。
// =============================================================================
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace ge
{
    class ThreadPool
    {
    public:
        // threadCount == 0 时取 hardware_concurrency()，仍为 0 则退化为 1
        explicit ThreadPool(std::size_t threadCount = 0);
        ~ThreadPool();

        ThreadPool(const ThreadPool&) = delete;
        ThreadPool& operator=(const ThreadPool&) = delete;

        template <typename F, typename... Args>
        auto Enqueue(F&& function, Args&&... args)
            -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>>
        {
            using ReturnType = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

            auto task = std::make_shared<std::packaged_task<ReturnType()>>(
                std::bind(std::forward<F>(function), std::forward<Args>(args)...));

            std::future<ReturnType> future = task->get_future();
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                if (m_Stopping)
                {
                    throw std::runtime_error("ThreadPool: 已停止，无法入队新任务");
                }
                m_Tasks.emplace([task]() { (*task)(); });
            }
            m_Condition.notify_one();
            return future;
        }

        std::size_t GetThreadCount() const { return m_ThreadCount; }

        std::size_t GetPendingCount() const
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            return m_Tasks.size();
        }

    private:
        void WorkerLoop();

        std::vector<std::thread> m_Workers;
        std::queue<std::function<void()>> m_Tasks;
        mutable std::mutex m_Mutex;
        std::condition_variable m_Condition;
        bool m_Stopping = false;
        std::size_t m_ThreadCount = 0;
    };
}
