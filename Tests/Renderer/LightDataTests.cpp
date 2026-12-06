#include <gtest/gtest.h>

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "GamesEngine/ECS/Registry.h"
#include "GamesEngine/Renderer/LightData.h"
#include "GamesEngine/Scene/Components/LightComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Systems/TransformSystem.h"

namespace
{
    // 光源的世界矩阵必须先由 TransformSystem 算好，CollectLights 才读得到
    void UpdateTransforms(ge::Registry& registry)
    {
        ge::TransformSystem system;
        system.OnUpdate(registry, 0.0f);
    }

    ge::Entity AddLight(ge::Registry& registry,
                        ge::LightType type,
                        const glm::vec3& position,
                        const glm::vec3& rotation,
                        const glm::vec3& color,
                        float intensity)
    {
        const ge::Entity entity = registry.CreateEntity("Light");
        auto& transform = registry.AddComponent<ge::TransformComponent>(entity);
        transform.Position = position;
        transform.Rotation = rotation;
        transform.Dirty = true;

        auto& light = registry.AddComponent<ge::LightComponent>(entity);
        light.Type = type;
        light.Color = color;
        light.Intensity = intensity;
        return entity;
    }
}

TEST(LightDataTests, EmptySceneProducesNoLights)
{
    ge::Registry registry;
    ge::GpuLight lights[ge::kMaxRendererLights];

    const ge::LightPackingResult result = CollectLights(registry, lights, ge::kMaxRendererLights);
    EXPECT_EQ(result.Count, 0u);
    EXPECT_EQ(result.Dropped, 0u);
}

TEST(LightDataTests, DirectionalLightPacksDirectionAndScaledColor)
{
    ge::Registry registry;
    AddLight(registry, ge::LightType::Directional, {0.0f, 10.0f, 0.0f}, {0.0f, 0.0f, 0.0f},
             {1.0f, 0.5f, 0.25f}, 2.0f);
    UpdateTransforms(registry);

    ge::GpuLight lights[ge::kMaxRendererLights];
    const ge::LightPackingResult result = CollectLights(registry, lights, ge::kMaxRendererLights);

    ASSERT_EQ(result.Count, 1u);
    EXPECT_EQ(lights[0].Type, ge::GpuLightType::Directional);

    // 未旋转时光线沿 -Z 传播
    EXPECT_NEAR(lights[0].Direction.x, 0.0f, 1.0e-5f);
    EXPECT_NEAR(lights[0].Direction.y, 0.0f, 1.0e-5f);
    EXPECT_NEAR(lights[0].Direction.z, -1.0f, 1.0e-5f);

    // 颜色已乘强度
    EXPECT_NEAR(lights[0].Color.r, 2.0f, 1.0e-5f);
    EXPECT_NEAR(lights[0].Color.g, 1.0f, 1.0e-5f);
    EXPECT_NEAR(lights[0].Color.b, 0.5f, 1.0e-5f);
}

TEST(LightDataTests, PointAndSpotLightsPackPositionAndCone)
{
    ge::Registry registry;
    AddLight(registry, ge::LightType::Point, {3.0f, 4.0f, 5.0f}, {0.0f, 0.0f, 0.0f}, {0.2f, 0.4f, 1.0f}, 1.0f);

    const ge::Entity spot = AddLight(registry, ge::LightType::Spot, {0.0f, 8.0f, 0.0f}, {-90.0f, 0.0f, 0.0f},
                                     {1.0f, 1.0f, 1.0f}, 3.0f);
    auto& spotLight = registry.GetComponent<ge::LightComponent>(spot);
    spotLight.Range = 25.0f;
    spotLight.InnerConeDegrees = 20.0f;
    spotLight.OuterConeDegrees = 40.0f;

    UpdateTransforms(registry);

    ge::GpuLight lights[ge::kMaxRendererLights];
    const ge::LightPackingResult result = CollectLights(registry, lights, ge::kMaxRendererLights);
    ASSERT_EQ(result.Count, 2u);

    // 按强度亮度降序：聚光 (3.0) 排在点光 (1.0) 前面
    EXPECT_EQ(lights[0].Type, ge::GpuLightType::Spot);
    EXPECT_NEAR(lights[0].Position.x, 0.0f, 1.0e-5f);
    EXPECT_NEAR(lights[0].Position.y, 8.0f, 1.0e-5f);

    // 绕 X 轴 -90 度后，光线朝下
    EXPECT_NEAR(lights[0].Direction.x, 0.0f, 1.0e-4f);
    EXPECT_NEAR(lights[0].Direction.y, -1.0f, 1.0e-4f);
    EXPECT_NEAR(lights[0].Direction.z, 0.0f, 1.0e-4f);

    EXPECT_NEAR(lights[0].InnerCos, std::cos(glm::radians(20.0f)), 1.0e-5f);
    EXPECT_NEAR(lights[0].OuterCos, std::cos(glm::radians(40.0f)), 1.0e-5f);
    EXPECT_NEAR(lights[0].Range, 25.0f, 1.0e-5f);

    EXPECT_EQ(lights[1].Type, ge::GpuLightType::Point);
    EXPECT_NEAR(lights[1].Position.z, 5.0f, 1.0e-5f);
}

TEST(LightDataTests, DirectionalLightIsOrderedFirstRegardlessOfIntensity)
{
    ge::Registry registry;
    AddLight(registry, ge::LightType::Point, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, 100.0f);
    AddLight(registry, ge::LightType::Directional, {0.0f, 10.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, 0.1f);
    UpdateTransforms(registry);

    ge::GpuLight lights[ge::kMaxRendererLights];
    const ge::LightPackingResult result = CollectLights(registry, lights, ge::kMaxRendererLights);

    ASSERT_EQ(result.Count, 2u);
    EXPECT_EQ(lights[0].Type, ge::GpuLightType::Directional);
    EXPECT_EQ(lights[1].Type, ge::GpuLightType::Point);
}

TEST(LightDataTests, LightsBeyondCapacityAreDropped)
{
    ge::Registry registry;
    for (int i = 0; i < 5; ++i)
    {
        AddLight(registry, ge::LightType::Point, {static_cast<float>(i), 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f},
                 {1.0f, 1.0f, 1.0f}, 1.0f);
    }
    UpdateTransforms(registry);

    ge::GpuLight lights[3];
    const ge::LightPackingResult result = CollectLights(registry, lights, 3);

    EXPECT_EQ(result.Count, 3u);
    EXPECT_EQ(result.Dropped, 2u);
}

TEST(LightDataTests, ChildLightUsesParentWorldTransform)
{
    ge::Registry registry;

    const ge::Entity parent = registry.CreateEntity("Parent");
    auto& parentTransform = registry.AddComponent<ge::TransformComponent>(parent);
    parentTransform.Position = {10.0f, 0.0f, 0.0f};
    parentTransform.Dirty = true;

    const ge::Entity child = AddLight(registry, ge::LightType::Point, {0.0f, 2.0f, 0.0f}, {0.0f, 0.0f, 0.0f},
                                      {1.0f, 1.0f, 1.0f}, 1.0f);
    registry.GetComponent<ge::TransformComponent>(child).Parent = parent;

    UpdateTransforms(registry);

    ge::GpuLight lights[ge::kMaxRendererLights];
    const ge::LightPackingResult result = CollectLights(registry, lights, ge::kMaxRendererLights);

    ASSERT_EQ(result.Count, 1u);
    EXPECT_NEAR(lights[0].Position.x, 10.0f, 1.0e-5f) << "子光源位置必须跟随父实体的世界变换";
    EXPECT_NEAR(lights[0].Position.y, 2.0f, 1.0e-5f);
}

TEST(LightDataTests, EntitiesWithoutLightComponentAreIgnored)
{
    ge::Registry registry;
    const ge::Entity entity = registry.CreateEntity("Mesh");
    registry.AddComponent<ge::TransformComponent>(entity);
    UpdateTransforms(registry);

    ge::GpuLight lights[ge::kMaxRendererLights];
    const ge::LightPackingResult result = CollectLights(registry, lights, ge::kMaxRendererLights);
    EXPECT_EQ(result.Count, 0u);
}
