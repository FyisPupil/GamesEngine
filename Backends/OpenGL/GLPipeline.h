#pragma once
// =============================================================================
// GLPipeline：RHIPipeline 的 OpenGL 实现
//
// OpenGL 没有「管线对象」的概念，这里是 program + VAO + 固定功能状态的组合：
//   - VAO 在创建时生成，顶点属性在 BindVertexBuffer 时写入
//   - 状态（深度/混合/剔除）在 SetPipeline 时应用
//   - uniform location 按名字缓存，避免每帧几十次字符串查找
// =============================================================================
#include <string>
#include <unordered_map>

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

        // 把顶点/实例缓冲的属性指针写进本管线的 VAO
        // instanceBuffer 为空时，PerInstance 属性会被禁用
        void SetupVertexAttributes(const GLBuffer& vertexBuffer,
                                   const GLBuffer* instanceBuffer = nullptr,
                                   std::uint32_t instanceOffsetBytes = 0) const;

        // 索引缓冲的绑定属于 VAO 状态
        void BindIndexBuffer(const GLBuffer& indexBuffer) const;

        unsigned int GetPrimitiveMode() const;
        unsigned int GetProgram() const { return m_Program; }

        // 找不到时返回 -1（glGetUniformLocation 的约定）
        int GetUniformLocation(const char* name) const;

    private:
        PipelineDesc m_Desc;
        unsigned int m_VAO = 0;
        unsigned int m_Program = 0;
        bool m_Valid = false;
        mutable std::unordered_map<std::string, int> m_UniformCache;
    };
}
