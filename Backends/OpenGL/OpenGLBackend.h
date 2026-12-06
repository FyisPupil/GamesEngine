#pragma once
// =============================================================================
// OpenGL 后端入口：把 GLDevice 注册进 RHI 工厂
//
// 用法（Sandbox / 编辑器启动时）：
//     ge::rhi::RegisterOpenGLBackend();
//     auto device = ge::rhi::CreateDevice(ge::rhi::GraphicsAPI::OpenGL, desc);
// =============================================================================
namespace ge::rhi
{
    void RegisterOpenGLBackend();
}
