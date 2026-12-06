#pragma once
// =============================================================================
// RHI 后端工厂：把「选哪个图形 API」和「引擎核心」解耦
//
// 用法：
//   ge::rhi::RegisterOpenGLBackend();                 // 由具体后端注册
//   auto device = ge::rhi::CreateDevice(GraphicsAPI::OpenGL, desc);
//
// 这样 Engine 不需要知道 OpenGL/Vulkan 的存在，新增后端只要注册即可。
// =============================================================================
#include <functional>
#include <memory>

#include "GamesEngine/RHI/RHIDevice.h"
#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    using DeviceFactory = std::function<std::unique_ptr<RHIDevice>(const DeviceDesc&)>;

    void RegisterBackendFactory(GraphicsAPI api, DeviceFactory factory);
    bool IsBackendAvailable(GraphicsAPI api);

    // 未注册的后端返回 nullptr，并打印错误
    std::unique_ptr<RHIDevice> CreateDevice(GraphicsAPI api, const DeviceDesc& desc = DeviceDesc{});
}
