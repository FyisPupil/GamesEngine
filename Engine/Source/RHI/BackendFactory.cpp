#include "GamesEngine/RHI/BackendFactory.h"

#include <unordered_map>

#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    namespace
    {
        std::unordered_map<GraphicsAPI, DeviceFactory>& Factories()
        {
            static std::unordered_map<GraphicsAPI, DeviceFactory> factories;
            return factories;
        }
    }

    void RegisterBackendFactory(GraphicsAPI api, DeviceFactory factory)
    {
        if (api == GraphicsAPI::None || !factory)
        {
            GE_CORE_ERROR("RegisterBackendFactory：非法参数");
            return;
        }

        Factories()[api] = std::move(factory);
        GE_CORE_INFO("RHI 后端已注册：{0}", ToString(api));
    }

    bool IsBackendAvailable(GraphicsAPI api)
    {
        const auto& factories = Factories();
        return factories.find(api) != factories.end();
    }

    std::unique_ptr<RHIDevice> CreateDevice(GraphicsAPI api, const DeviceDesc& desc)
    {
        const auto& factories = Factories();
        const auto iterator = factories.find(api);
        if (iterator == factories.end())
        {
            GE_CORE_ERROR("RHI 后端未注册：{0}（是否忘记调用 Register*Backend()？）", ToString(api));
            return nullptr;
        }
        return iterator->second(desc);
    }
}
