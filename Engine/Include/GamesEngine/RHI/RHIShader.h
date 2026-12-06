#pragma once
// =============================================================================
// RHIShader：着色器程序的统一抽象
//
// 阶段 05/06 里它是一次链接完成的 program（vertex + fragment）；
// 阶段 11 换成 Vulkan 后可能拆成多个 stage 对象，届时再演进接口。
// =============================================================================
#include <string>

namespace ge::rhi
{
    class RHIShader
    {
    public:
        virtual ~RHIShader() = default;

        virtual bool IsValid() const = 0;
        virtual const std::string& GetDebugName() const = 0;
    };
}
