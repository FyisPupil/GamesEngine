#include "GamesEngine/Scene/SceneSerializer.h"

#include <vector>

#include <nlohmann/json.hpp>

#include "GamesEngine/Core/FileSystem.h"
#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Scene/Components/CameraComponent.h"
#include "GamesEngine/Scene/Components/LightComponent.h"
#include "GamesEngine/Scene/Components/MaterialComponent.h"
#include "GamesEngine/Scene/Components/MeshComponent.h"
#include "GamesEngine/Scene/Components/NameComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Components/VelocityComponent.h"
#include "GamesEngine/Scene/Scene.h"

namespace ge
{
    namespace
    {
        using json = nlohmann::json;

        json Vec2ToJson(const glm::vec2& value)
        {
            return json::array({value.x, value.y});
        }

        json Vec3ToJson(const glm::vec3& value)
        {
            return json::array({value.x, value.y, value.z});
        }

        json Vec4ToJson(const glm::vec4& value)
        {
            return json::array({value.x, value.y, value.z, value.w});
        }

        glm::vec2 JsonToVec2(const json& value, const glm::vec2& fallback = glm::vec2(0.0f))
        {
            if (!value.is_array() || value.size() < 2)
            {
                return fallback;
            }
            return glm::vec2(value[0].get<float>(), value[1].get<float>());
        }

        glm::vec3 JsonToVec3(const json& value, const glm::vec3& fallback = glm::vec3(0.0f))
        {
            if (!value.is_array() || value.size() < 3)
            {
                return fallback;
            }
            return glm::vec3(value[0].get<float>(), value[1].get<float>(), value[2].get<float>());
        }

        glm::vec4 JsonToVec4(const json& value, const glm::vec4& fallback = glm::vec4(1.0f))
        {
            if (!value.is_array() || value.size() < 4)
            {
                return fallback;
            }
            return glm::vec4(value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>());
        }
    }

    std::string SceneSerializer::Serialize(const Scene& scene)
    {
        const Registry& registry = scene.GetRegistry();

        std::vector<Entity> entities;
        registry.EachEntity([&entities](Entity entity) { entities.push_back(entity); });

        // 父实体用「数组下标」表示，加载时同一顺序重建，天然稳定
        std::unordered_map<Entity, int> indexOf;
        indexOf.reserve(entities.size());
        for (std::size_t i = 0; i < entities.size(); ++i)
        {
            indexOf.emplace(entities[i], static_cast<int>(i));
        }

        json root;
        root["version"] = kFormatVersion;
        root["name"] = scene.GetName();
        root["entities"] = json::array();

        for (Entity entity : entities)
        {
            json item;

            if (const auto* name = registry.TryGetComponent<NameComponent>(entity))
            {
                item["name"] = name->Name;
            }

            if (const auto* transform = registry.TryGetComponent<TransformComponent>(entity))
            {
                json parent = -1;
                if (transform->Parent != NullEntity)
                {
                    const auto found = indexOf.find(transform->Parent);
                    if (found != indexOf.end())
                    {
                        parent = found->second;
                    }
                }

                item["transform"] = {
                    {"position", Vec3ToJson(transform->Position)},
                    {"rotation", Vec3ToJson(transform->Rotation)},
                    {"scale", Vec3ToJson(transform->Scale)},
                    {"parent", parent},
                };
            }

            if (const auto* camera = registry.TryGetComponent<CameraComponent>(entity))
            {
                item["camera"] = {
                    {"fov", camera->Camera.GetFovDegrees()},
                    {"near", camera->Camera.GetNearClip()},
                    {"far", camera->Camera.GetFarClip()},
                    {"primary", camera->Primary},
                    {"fixedAspect", camera->FixedAspect},
                };
            }

            if (const auto* light = registry.TryGetComponent<LightComponent>(entity))
            {
                item["light"] = {
                    {"type", static_cast<int>(light->Type)},
                    {"color", Vec3ToJson(light->Color)},
                    {"intensity", light->Intensity},
                    {"range", light->Range},
                    {"innerCone", light->InnerConeDegrees},
                    {"outerCone", light->OuterConeDegrees},
                    {"castShadows", light->CastShadows},
                };
            }

            if (const auto* mesh = registry.TryGetComponent<MeshComponent>(entity))
            {
                if (!mesh->SourcePath.empty())
                {
                    item["mesh"] = {
                        {"sourcePath", mesh->SourcePath},
                        {"meshIndex", mesh->MeshIndex},
                        {"materialSlot", mesh->MaterialSlot},
                        {"visible", mesh->Visible},
                        {"castShadow", mesh->CastShadow},
                    };
                }
            }

            if (const auto* material = registry.TryGetComponent<MaterialComponent>(entity))
            {
                item["material"] = {
                    {"albedo", Vec4ToJson(material->Albedo)},
                    {"metallic", material->Metallic},
                    {"roughness", material->Roughness},
                    {"ambientOcclusion", material->AmbientOcclusion},
                    {"emissive", Vec3ToJson(material->Emissive)},
                    {"emissiveStrength", material->EmissiveStrength},
                    {"uvScale", Vec2ToJson(material->UvScale)},
                    {"uvOffset", Vec2ToJson(material->UvOffset)},
                    {"shaderPath", material->ShaderPath},
                };
            }

            if (const auto* velocity = registry.TryGetComponent<VelocityComponent>(entity))
            {
                item["velocity"] = {
                    {"linear", Vec3ToJson(velocity->Linear)},
                    {"angular", Vec3ToJson(velocity->AngularDegrees)},
                };
            }

            root["entities"].push_back(std::move(item));
        }

        return root.dump(2);
    }

    bool SceneSerializer::Deserialize(Scene& scene, const std::string& text)
    {
        json root;
        try
        {
            root = json::parse(text);
        }
        catch (const std::exception& exception)
        {
            GE_CORE_ERROR("场景解析失败：{0}", exception.what());
            return false;
        }

        if (!root.is_object() || !root.contains("entities") || !root["entities"].is_array())
        {
            GE_CORE_ERROR("场景格式不正确：缺少 entities 数组");
            return false;
        }

        scene.Clear();
        if (root.contains("name") && root["name"].is_string())
        {
            scene.SetName(root["name"].get<std::string>());
        }

        const json& items = root["entities"];
        std::vector<Entity> created;
        created.reserve(items.size());
        for (const json& item : items)
        {
            const std::string name = item.value("name", std::string("Entity"));
            created.push_back(scene.CreateEntity(name));
        }

        Registry& registry = scene.GetRegistry();
        std::vector<std::pair<std::size_t, int>> pendingParents;

        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const json& item = items[i];
            const Entity entity = created[i];

            if (auto* name = registry.TryGetComponent<NameComponent>(entity); name != nullptr && item.contains("name"))
            {
                name->Name = item["name"].get<std::string>();
            }

            if (item.contains("transform"))
            {
                const json& node = item["transform"];
                auto& transform = registry.AddComponent<TransformComponent>(entity);
                transform.Position = JsonToVec3(node.value("position", json::array({0.0f, 0.0f, 0.0f})));
                transform.Rotation = JsonToVec3(node.value("rotation", json::array({0.0f, 0.0f, 0.0f})));
                transform.Scale = JsonToVec3(node.value("scale", json::array({1.0f, 1.0f, 1.0f})), glm::vec3(1.0f));
                transform.Dirty = true;

                const int parentIndex = node.value("parent", -1);
                if (parentIndex >= 0 && static_cast<std::size_t>(parentIndex) < created.size())
                {
                    pendingParents.emplace_back(i, parentIndex);
                }
            }

            if (item.contains("camera"))
            {
                const json& node = item["camera"];
                auto& camera = registry.AddComponent<CameraComponent>(entity);
                camera.Camera.SetFovDegrees(node.value("fov", 60.0f));
                camera.Camera.SetClipPlanes(node.value("near", 0.1f), node.value("far", 1000.0f));
                camera.Primary = node.value("primary", true);
                camera.FixedAspect = node.value("fixedAspect", false);
            }

            if (item.contains("light"))
            {
                const json& node = item["light"];
                auto& light = registry.AddComponent<LightComponent>(entity);
                light.Type = static_cast<LightType>(node.value("type", 0));
                light.Color = JsonToVec3(node.value("color", json::array({1.0f, 1.0f, 1.0f})), glm::vec3(1.0f));
                light.Intensity = node.value("intensity", 1.0f);
                light.Range = node.value("range", 10.0f);
                light.InnerConeDegrees = node.value("innerCone", 15.0f);
                light.OuterConeDegrees = node.value("outerCone", 30.0f);
                light.CastShadows = node.value("castShadows", true);
            }

            if (item.contains("mesh"))
            {
                const json& node = item["mesh"];
                auto& mesh = registry.AddComponent<MeshComponent>(entity);
                mesh.SourcePath = node.value("sourcePath", std::string());
                mesh.MeshIndex = node.value("meshIndex", 0u);
                mesh.MaterialSlot = node.value("materialSlot", 0u);
                mesh.Visible = node.value("visible", true);
                mesh.CastShadow = node.value("castShadow", true);
            }

            if (item.contains("material"))
            {
                const json& node = item["material"];
                auto& material = registry.AddComponent<MaterialComponent>(entity);
                material.Albedo = JsonToVec4(node.value("albedo", json::array({1.0f, 1.0f, 1.0f, 1.0f})));
                material.Metallic = node.value("metallic", 0.0f);
                material.Roughness = node.value("roughness", 0.5f);
                material.AmbientOcclusion = node.value("ambientOcclusion", 1.0f);
                material.Emissive = JsonToVec3(node.value("emissive", json::array({0.0f, 0.0f, 0.0f})));
                material.EmissiveStrength = node.value("emissiveStrength", 0.0f);
                material.UvScale = JsonToVec2(node.value("uvScale", json::array({1.0f, 1.0f})), glm::vec2(1.0f));
                material.UvOffset = JsonToVec2(node.value("uvOffset", json::array({0.0f, 0.0f})));
                material.ShaderPath = node.value("shaderPath", std::string());
            }

            if (item.contains("velocity"))
            {
                const json& node = item["velocity"];
                auto& velocity = registry.AddComponent<VelocityComponent>(entity);
                velocity.Linear = JsonToVec3(node.value("linear", json::array({0.0f, 0.0f, 0.0f})));
                velocity.AngularDegrees = JsonToVec3(node.value("angular", json::array({0.0f, 0.0f, 0.0f})));
            }
        }

        // 父引用必须在所有实体创建完之后再连，顺序无关
        for (const auto& [childIndex, parentIndex] : pendingParents)
        {
            scene.SetParent(created[childIndex], created[static_cast<std::size_t>(parentIndex)]);
        }

        return true;
    }

    bool SceneSerializer::Save(const Scene& scene, const std::filesystem::path& path)
    {
        const std::string text = Serialize(scene);
        if (!FileSystem::WriteTextFile(path, text))
        {
            GE_CORE_ERROR("场景保存失败：{0}", FileSystem::ToUtf8(path));
            return false;
        }
        GE_CORE_INFO("场景已保存：{0}", FileSystem::ToUtf8(path));
        return true;
    }

    bool SceneSerializer::Load(Scene& scene, const std::filesystem::path& path)
    {
        std::string text;
        if (!FileSystem::ReadTextFile(path, text))
        {
            GE_CORE_ERROR("场景读取失败：{0}", FileSystem::ToUtf8(path));
            return false;
        }
        if (!Deserialize(scene, text))
        {
            return false;
        }
        GE_CORE_INFO("场景已加载：{0}", FileSystem::ToUtf8(path));
        return true;
    }
}
