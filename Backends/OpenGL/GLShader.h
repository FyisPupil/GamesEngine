#pragma once
// =============================================================================
// GLShader：RHIShader 的 OpenGL 实现（编译 GLSL → 链接 program）
// =============================================================================
#include <string>

#include "GamesEngine/RHI/RHIShader.h"
#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    class GLShader final : public RHIShader
    {
    public:
        explicit GLShader(const ShaderDesc& desc);
        ~GLShader() override;

        GLShader(const GLShader&) = delete;
        GLShader& operator=(const GLShader&) = delete;

        bool IsValid() const override { return m_Valid; }
        const std::string& GetDebugName() const override { return m_DebugName; }

        unsigned int GetProgram() const { return m_Program; }

    private:
        unsigned int CompileStage(unsigned int stage, const std::string& source, const char* stageName);

        unsigned int m_Program = 0;
        bool m_Valid = false;
        std::string m_DebugName;
    };
}
