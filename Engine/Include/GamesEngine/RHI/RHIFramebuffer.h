#pragma once
// =============================================================================
// RHIFramebuffer：离屏渲染目标
//
// 颜色附件本身就是一个 RHITexture，因此渲染完成后可以直接作为纹理采样
// （阶段 10 编辑器的 SceneView 就依赖这个能力）。
// =============================================================================
#include <cstdint>

#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    class RHITexture;

    class RHIFramebuffer
    {
    public:
        virtual ~RHIFramebuffer() = default;

        virtual std::uint32_t GetWidth() const = 0;
        virtual std::uint32_t GetHeight() const = 0;

        virtual bool IsValid() const = 0;

        // 颜色附件；仅深度目标时返回 nullptr
        virtual RHITexture* GetColorAttachment() = 0;

        // 深度附件纹理；深度是 renderbuffer 时返回 nullptr
        virtual RHITexture* GetDepthAttachment() = 0;
    };
}
