#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "GamesEngine/Core/FileSystem.h"
#include "GamesEngine/Scene/Components/CameraComponent.h"
#include "GamesEngine/Scene/Components/LightComponent.h"
#include "GamesEngine/Scene/Components/MaterialComponent.h"
#include "GamesEngine/Scene/Components/MeshComponent.h"
#include "GamesEngine/Scene/Components/NameComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Components/VelocityComponent.h"
#include "GamesEngine/Scene/Scene.h"
#include "GamesEngine/Scene/SceneSerializer.h"

namespace
{
    ge::Entity FindByName(ge::Scene& scene, const std::string& name)
    {
        ge::Entity found = ge::NullEntity;
        auto view = scene.GetRegistry().View<ge::NameComponent>();
        view.each([&](ge::Entity entity, ge::NameComponent& component) {
            if (found == ge::NullEntity && component.Name == name)
            {
                found = entity;
            }
        });
        return found;
    }
}

TEST(SceneSerializerTests, RoundTripPreservesComponents)
{
    ge::Scene source("TestScene");
    auto& registry = source.GetRegistry();

    const ge::Entity camera = source.CreateEntity("Main Camera");
    auto& cameraTransform = registry.AddComponent<ge::TransformComponent>(camera);
    cameraTransform.Position = {1.0f, 2.0f, 3.0f};
    cameraTransform.Rotation = {0.0f, 45.0f, 0.0f};
    auto& cameraComponent = registry.AddComponent<ge::CameraComponent>(camera, 75.0f, 0.5f, 500.0f);
    cameraComponent.Primary = true;

    const ge::Entity sun = source.CreateEntity("Sun");
    registry.AddComponent<ge::TransformComponent>(sun).Rotation = {-45.0f, 30.0f, 0.0f};
    auto& light = registry.AddComponent<ge::LightComponent>(sun);
    light.Type = ge::LightType::Directional;
    light.Intensity = 3.5f;
    light.Color = {1.0f, 0.95f, 0.8f};

    const ge::Entity cube = source.CreateEntity("Cube");
    auto& cubeTransform = registry.AddComponent<ge::TransformComponent>(cube);
    cubeTransform.Position = {0.0f, 0.5f, -2.0f};
    cubeTransform.Scale = {0.5f, 0.5f, 0.5f};
    auto& mesh = registry.AddComponent<ge::MeshComponent>(cube);
    mesh.SourcePath = "assets/cube.obj";
    mesh.MeshIndex = 2;
    auto& material = registry.AddComponent<ge::MaterialComponent>(cube);
    material.Albedo = {0.8f, 0.2f, 0.1f, 1.0f};
    material.Metallic = 0.9f;
    material.Roughness = 0.15f;
    material.UvScale = {2.0f, 3.0f};

    // 运动中的实体
    const ge::Entity mover = source.CreateEntity("Mover");
    registry.AddComponent<ge::TransformComponent>(mover);
    auto& velocity = registry.AddComponent<ge::VelocityComponent>(mover);
    velocity.Linear = {0.0f, -1.0f, 0.0f};

    // 层级：Cube 是 Camera 的子节点
    ASSERT_TRUE(source.SetParent(cube, camera));

    const std::string text = ge::SceneSerializer::Serialize(source);

    ge::Scene restored("Untitled");
    ASSERT_TRUE(ge::SceneSerializer::Deserialize(restored, text));

    EXPECT_EQ(restored.GetName(), "TestScene");
    EXPECT_EQ(restored.GetRegistry().GetEntityCount(), source.GetRegistry().GetEntityCount());

    const ge::Entity restoredCamera = FindByName(restored, "Main Camera");
    ASSERT_NE(restoredCamera, ge::NullEntity);
    const auto& restoredCameraTransform = restored.GetRegistry().GetComponent<ge::TransformComponent>(restoredCamera);
    EXPECT_NEAR(restoredCameraTransform.Position.x, 1.0f, 1.0e-6f);
    EXPECT_NEAR(restoredCameraTransform.Position.z, 3.0f, 1.0e-6f);
    EXPECT_NEAR(restoredCameraTransform.Rotation.y, 45.0f, 1.0e-6f);

    const auto& restoredCameraComponent = restored.GetRegistry().GetComponent<ge::CameraComponent>(restoredCamera);
    EXPECT_NEAR(restoredCameraComponent.Camera.GetFovDegrees(), 75.0f, 1.0e-6f);
    EXPECT_NEAR(restoredCameraComponent.Camera.GetNearClip(), 0.5f, 1.0e-6f);
    EXPECT_NEAR(restoredCameraComponent.Camera.GetFarClip(), 500.0f, 1.0e-6f);
    EXPECT_TRUE(restoredCameraComponent.Primary);

    const ge::Entity restoredSun = FindByName(restored, "Sun");
    ASSERT_NE(restoredSun, ge::NullEntity);
    const auto& restoredLight = restored.GetRegistry().GetComponent<ge::LightComponent>(restoredSun);
    EXPECT_EQ(restoredLight.Type, ge::LightType::Directional);
    EXPECT_NEAR(restoredLight.Intensity, 3.5f, 1.0e-6f);

    const ge::Entity restoredCube = FindByName(restored, "Cube");
    ASSERT_NE(restoredCube, ge::NullEntity);
    const auto& restoredMesh = restored.GetRegistry().GetComponent<ge::MeshComponent>(restoredCube);
    EXPECT_EQ(restoredMesh.SourcePath, "assets/cube.obj");
    EXPECT_EQ(restoredMesh.MeshIndex, 2u);

    const auto& restoredMaterial = restored.GetRegistry().GetComponent<ge::MaterialComponent>(restoredCube);
    EXPECT_NEAR(restoredMaterial.Metallic, 0.9f, 1.0e-6f);
    EXPECT_NEAR(restoredMaterial.Roughness, 0.15f, 1.0e-6f);
    EXPECT_NEAR(restoredMaterial.UvScale.y, 3.0f, 1.0e-6f);

    // 父子关系必须还原
    const auto& restoredCubeTransform = restored.GetRegistry().GetComponent<ge::TransformComponent>(restoredCube);
    EXPECT_EQ(restoredCubeTransform.Parent, restoredCamera);

    // 世界矩阵应当在 OnUpdate 后正确传播：
    // 父实体在 (1,2,3) 且绕 Y 转 45 度，子实体局部 (0, 0.5, -2)
    // 世界 x = 1 + (-2)*sin(45°)，世界 z = 3 + (-2)*cos(45°)
    restored.OnUpdate(0.016f);
    const glm::vec3 worldPosition = restored.GetRegistry().GetComponent<ge::TransformComponent>(restoredCube).GetWorldPosition();
    const float sin45 = std::sin(glm::radians(45.0f));
    const float cos45 = std::cos(glm::radians(45.0f));
    EXPECT_NEAR(worldPosition.x, 1.0f - 2.0f * sin45, 1.0e-4f);
    EXPECT_NEAR(worldPosition.y, 2.0f + 0.5f, 1.0e-4f);
    EXPECT_NEAR(worldPosition.z, 3.0f - 2.0f * cos45, 1.0e-4f);
}

TEST(SceneSerializerTests, SaveAndLoadFile)
{
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "gamesengine_scene_serializer_test.json";

    ge::Scene source("FileScene");
    const ge::Entity entity = source.CreateEntity("OnlyEntity");
    source.GetRegistry().AddComponent<ge::TransformComponent>(entity).Position = {7.0f, 8.0f, 9.0f};

    ASSERT_TRUE(ge::SceneSerializer::Save(source, path));
    ASSERT_TRUE(ge::FileSystem::Exists(path));

    ge::Scene loaded("Placeholder");
    ASSERT_TRUE(ge::SceneSerializer::Load(loaded, path));

    EXPECT_EQ(loaded.GetName(), "FileScene");
    EXPECT_EQ(loaded.GetRegistry().GetEntityCount(), 1u);

    const ge::Entity restored = FindByName(loaded, "OnlyEntity");
    ASSERT_NE(restored, ge::NullEntity);
    EXPECT_NEAR(loaded.GetRegistry().GetComponent<ge::TransformComponent>(restored).Position.y, 8.0f, 1.0e-6f);

    std::error_code ec;
    std::filesystem::remove(path, ec);
}

TEST(SceneSerializerTests, InvalidInputIsRejectedWithoutClearingScene)
{
    ge::Scene scene("KeepMe");
    scene.CreateEntity("Survivor");

    EXPECT_FALSE(ge::SceneSerializer::Deserialize(scene, "{ this is not json"));
    EXPECT_EQ(scene.GetName(), "KeepMe");
    EXPECT_EQ(scene.GetRegistry().GetEntityCount(), 1u);

    EXPECT_FALSE(ge::SceneSerializer::Deserialize(scene, R"({"version":1})")); // 缺 entities
    EXPECT_EQ(scene.GetRegistry().GetEntityCount(), 1u);
}

TEST(SceneSerializerTests, RuntimeHandlesAreNotSerialized)
{
    ge::Scene scene("Handles");
    const ge::Entity entity = scene.CreateEntity("Mesh");
    auto& mesh = scene.GetRegistry().AddComponent<ge::MeshComponent>(entity);
    mesh.SourcePath = "assets/thing.gltf";
    mesh.RenderHandle = 0xDEADBEEF;

    auto& material = scene.GetRegistry().AddComponent<ge::MaterialComponent>(entity);
    material.AlbedoTexture = 0x1234;

    const std::string text = ge::SceneSerializer::Serialize(scene);
    EXPECT_EQ(text.find("renderHandle"), std::string::npos);
    EXPECT_EQ(text.find("albedoTexture"), std::string::npos);

    ge::Scene restored("X");
    ASSERT_TRUE(ge::SceneSerializer::Deserialize(restored, text));
    const ge::Entity restoredEntity = FindByName(restored, "Mesh");
    ASSERT_NE(restoredEntity, ge::NullEntity);
    EXPECT_EQ(restored.GetRegistry().GetComponent<ge::MeshComponent>(restoredEntity).RenderHandle, 0u);
    EXPECT_EQ(restored.GetRegistry().GetComponent<ge::MaterialComponent>(restoredEntity).AlbedoTexture, 0u);
}
