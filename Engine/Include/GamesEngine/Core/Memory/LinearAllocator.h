#pragma once
// =============================================================================
// LinearAllocator：线性 bump 分配器（计划 7.2 的 Linear / Frame Allocator 基础）
//
// 特点：
//   - 构造时一次性申请 capacity 字节，之后分配只移动偏移量，无锁、无碎片、极快；
//   - Reset() 一次性回收全部内存，不理解单个对象的生命周期；
//   - 适合：每帧临时数据、加载期临时缓冲、GPU 上传暂存。
//
// 注意：不适合需要单独 delete 的对象；Reset 前必须保证对象已析构。
// =============================================================================
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace ge
{
    class LinearAllocator
    {
    public:
        explicit LinearAllocator(std::size_t capacity);
        ~LinearAllocator();

        LinearAllocator(const LinearAllocator&) = delete;
        LinearAllocator& operator=(const LinearAllocator&) = delete;
        LinearAllocator(LinearAllocator&&) = delete;
        LinearAllocator& operator=(LinearAllocator&&) = delete;

        // 分配 size 字节，按 alignment 对齐；空间不足返回 nullptr
        void* Allocate(std::size_t size, std::size_t alignment = 16);

        // 在分配器上构造对象（不做异常回滚，失败返回 nullptr）
        template <typename T, typename... Args>
        T* New(Args&&... args)
        {
            void* memory = Allocate(sizeof(T), alignof(T));
            if (memory == nullptr)
            {
                return nullptr;
            }
            return new (memory) T(std::forward<Args>(args)...);
        }

        void Reset();

        std::size_t GetCapacity() const { return m_Capacity; }
        std::size_t GetUsed() const { return m_Offset; }
        std::size_t GetRemaining() const { return m_Capacity - m_Offset; }
        float GetUsageRatio() const;

    private:
        std::uint8_t* m_Data = nullptr;
        std::size_t m_Capacity = 0;
        std::size_t m_Offset = 0;
    };

    // FrameAllocator：每帧开头 Reset 一次的线性分配器，语义上就是 LinearAllocator
    using FrameAllocator = LinearAllocator;
}
