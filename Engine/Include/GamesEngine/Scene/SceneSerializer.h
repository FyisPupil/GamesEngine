#pragma once
// =============================================================================
// SceneSerializer：场景 ↔ JSON 文本
//
// 只序列化「数据组件」：Name / Transform / Camera / Light / Mesh / Material / Velocity。
// 运行时句柄（RenderHandle、AlbedoTexture）不落盘——它们是后端资源，加载后重新生成。
// 将来换成二进制或场景资产格式时，替换本类即可，Scene 不用改。
// =============================================================================
#include <filesystem>
#include <string>

namespace ge
{
    class Scene;

    class SceneSerializer
    {
    public:
        static constexpr int kFormatVersion = 1;

        static std::string Serialize(const Scene& scene);
        static bool Deserialize(Scene& scene, const std::string& json);

        static bool Save(const Scene& scene, const std::filesystem::path& path);
        static bool Load(Scene& scene, const std::filesystem::path& path);
    };
}
