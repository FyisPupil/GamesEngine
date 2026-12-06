#pragma once
// =============================================================================
// GLPipeline：RHIPipeline 的 OpenGL 实现
//
// OpenGL 没有「管线对象」的概念，这里是 program + VAO + 固定功能状态的组合：
//   - VAO 在创建时生成，顶点属性在 BindVertexBuffer 时写入
//   - 状态（深度/混合/剔除）在 SetPipeline 时应用
// =============================================================================
#include <string>

#include "GamesEngine/RHI/RHIPipeline.h"

namespace ge::rhi
{
    class GLBuffer;

    class GLPipeline final : public RHIPipeline
    {
    public:
        explicit GLPipeline(const PipelineDesc& desc);
        ~GLPipeline() override;

        GLPipeline(const GLPipeline&) = delete;
        GLPipeline& operator=(const GLPipeline&) = delete;

        bool IsValid() const override { return m_Valid; }
        const PipelineDesc& GetDesc() const override { return m_Desc; }

        // 应用着色器与固定功能状态
        void Apply() const;

        // 把顶点缓冲的属性指针写进本管线的 VAO
        void SetupVertexAttributes(const GLBuffer& vertexBuffer) const;

        // 索引缓冲的绑定属于 VAO 状态
        void BindIndexBuffer(const GLBuffer& indexBuffer) const;

        unsigned int GetPrimitiveMode() const;

    private:
        PipelineDesc m_Desc;
        unsigned int m_VAO = 0;
        bool m_Valid = false;
    };
}
