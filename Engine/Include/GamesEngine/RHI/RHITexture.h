#pragma once
// =============================================================================
// RHITexture：2D 纹理抽象
//
// 采样状态不在这里（见 RHISampler）——这样 Vulkan 后端的 image view 与
// sampler 才能保持分离，OpenGL 后端用 glBindSampler 模拟同样的语义。
// =============================================================================
#include <cstdint>

#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    class RHITexture
    {
    public:
        virtual ~RHITexture() = default;

        virtual std::uint32_t GetWidth() const = 0;
        virtual std::uint32_t GetHeight() const = 0;
        virtual TextureFormat GetFormat() const = 0;

        // 上传/更新一块子区域；data 的格式与创建时一致（RGBA8 为 4 字节/像素）
        virtual void Update(const void* data,
                            std::uint32_t width,
                            std::uint32_t height,
                            std::uint32_t offsetX = 0,
                            std::uint32_t offsetY = 0) = 0;
    };
}
