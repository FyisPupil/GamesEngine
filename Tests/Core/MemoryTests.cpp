#include <gtest/gtest.h>

#include <cstdint>

#include "GamesEngine/Core/Memory/LinearAllocator.h"

namespace
{
    struct alignas(32) Aligned32
    {
        float values[8];
    };
}

TEST(LinearAllocatorTests, AllocateIsAlignedAndBumps)
{
    ge::LinearAllocator allocator(1024);
    EXPECT_EQ(allocator.GetCapacity(), 1024u);
    EXPECT_EQ(allocator.GetUsed(), 0u);

    void* first = allocator.Allocate(16, 16);
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(first) % 16, 0u);

    void* second = allocator.Allocate(32, 32);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(second) % 32, 0u);
    EXPECT_GT(allocator.GetUsed(), 0u);
    EXPECT_LT(allocator.GetUsed(), allocator.GetCapacity());
}

TEST(LinearAllocatorTests, ReturnsNullWhenOutOfMemory)
{
    ge::LinearAllocator allocator(64);

    EXPECT_NE(allocator.Allocate(64, 1), nullptr);
    EXPECT_EQ(allocator.Allocate(1, 1), nullptr); // 已用尽
}

TEST(LinearAllocatorTests, ResetReclaimsEverything)
{
    ge::LinearAllocator allocator(256);
    allocator.Allocate(128, 8);
    EXPECT_EQ(allocator.GetRemaining(), 128u);

    allocator.Reset();
    EXPECT_EQ(allocator.GetUsed(), 0u);
    EXPECT_EQ(allocator.GetRemaining(), 256u);
    EXPECT_EQ(allocator.GetUsageRatio(), 0.0f);
}

TEST(LinearAllocatorTests, NewConstructsAlignedObjects)
{
    ge::LinearAllocator allocator(512);

    Aligned32* object = allocator.New<Aligned32>();
    ASSERT_NE(object, nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(object) % alignof(Aligned32), 0u);

    object->values[0] = 1.5f;
    EXPECT_FLOAT_EQ(object->values[0], 1.5f);
}

TEST(LinearAllocatorTests, RejectsNonPowerOfTwoAlignment)
{
    ge::LinearAllocator allocator(128);
    EXPECT_EQ(allocator.Allocate(8, 3), nullptr);
}

TEST(LinearAllocatorTests, ZeroSizeReturnsNull)
{
    ge::LinearAllocator allocator(128);
    EXPECT_EQ(allocator.Allocate(0, 8), nullptr);
}
