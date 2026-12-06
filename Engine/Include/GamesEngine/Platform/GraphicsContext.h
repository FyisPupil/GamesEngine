#pragma once
// =============================================================================
// GraphicsContext：图形上下文初始化 + 只读信息
//
// 公共接口里没有任何 GL 类型（没有 GLuint/Glenum），后端细节全部藏在
// Source/Platform/GL/ 内部。阶段 05 引入 RHI 后，这里会成为 RHIDevice 的
// 创建入口之一。
// =============================================================================
#include <string>

namespace ge
{
    struct GraphicsContextInfo
    {
        std::string Version;
        std::string Vendor;
        std::string Renderer;
        std::string ShadingLanguageVersion;
    };

    class GraphicsContext
    {
    public:
        // 必须在窗口/GL 上下文创建并 make current 之后调用
        static bool Initialize();
        static void Shutdown();
        static bool IsInitialized();

        static const GraphicsContextInfo& GetInfo();
    };
}
