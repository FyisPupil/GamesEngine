#include "OpenGLBackend.h"

#include "GLDevice.h"
#include "GamesEngine/Core/Log.h"
#include "GamesEngine/RHI/BackendFactory.h"

namespace ge::rhi
{
    void RegisterOpenGLBackend()
    {
        static bool registered = false;
        if (registered)
        {
            return;
        }

        RegisterBackendFactory(GraphicsAPI::OpenGL,
                               [](const DeviceDesc& desc) -> std::unique_ptr<RHIDevice> {
                                   auto device = std::make_unique<GLDevice>(desc);
                                   if (!device->IsValid())
                                   {
                                       GE_CORE_ERROR("OpenGL 设备创建失败");
                                       return nullptr;
                                   }
                                   return device;
                               });
        registered = true;
    }
}
