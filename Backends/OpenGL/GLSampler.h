#pragma once
// =============================================================================
// GLSampler：RHISampler 的 OpenGL 实现（glGenSamplers + glBindSampler）
//
// 用采样器对象而不是直接改纹理参数，是为了让「纹理」与「采样状态」在
// 接口层面分离——Vulkan 里这两者是不同的对象，提前对齐可以减少后期返工。
// =============================================================================
#include "GamesEngine/RHI/RHISampler.h"

namespace ge::rhi
{
    class GLSampler final : public RHISampler
    {
    public:
        explicit GLSampler(const SamplerDesc& desc);
        ~GLSampler() override;

        GLSampler(const GLSampler&) = delete;
        GLSampler& operator=(const GLSampler&) = delete;

        const SamplerDesc& GetDesc() const override { return m_Desc; }

        unsigned int GetHandle() const { return m_Handle; }

    private:
        SamplerDesc m_Desc;
        unsigned int m_Handle = 0;
    };
}
