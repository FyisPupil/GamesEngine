#include <gtest/gtest.h>

#include <string>

#include "GamesEngine/ECS/Registry.h"
#include "GamesEngine/Scene/Components/NameComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Components/VelocityComponent.h"
#include "GamesEngine/Scene/Systems/TransformSystem.h"

TEST(RegistryTests, CreateEntityAttachesNameComponent)
{
    ge::Registry registry;
    EXPECT_EQ(registry.GetEntityCount(), 0u);

    const ge::Entity entity = registry.CreateEntity("Player");
    EXPECT_TRUE(registry.IsValid(entity));
    EXPECT_EQ(registry.GetEntityCount(), 1u);

    ASSERT_TRUE(registry.HasComponent<ge::NameComponent>(entity));
    EXPECT_EQ(registry.GetComponent<ge::NameComponent>(entity).Name, "Player");
}

TEST(RegistryTests, AddGetHasRemoveComponent)
{
    ge::Registry registry;
    const ge::Entity entity = registry.CreateEntity();

    EXPECT_FALSE(registry.HasComponent<ge::TransformComponent>(entity));
    EXPECT_EQ(registry.TryGetComponent<ge::TransformComponent>(entity), nullptr);

    auto& transform = registry.AddComponent<ge::TransformComponent>(entity);
    transform.Position = {1.0f, 2.0f, 3.0f};

    EXPECT_TRUE(registry.HasComponent<ge::TransformComponent>(entity));
    EXPECT_EQ(registry.GetComponent<ge::TransformComponent>(entity).Position, glm::vec3(1.0f, 2.0f, 3.0f));
    ASSERT_NE(registry.TryGetComponent<ge::TransformComponent>(entity), nullptr);

    registry.RemoveComponent<ge::TransformComponent>(entity);
    EXPECT_FALSE(registry.HasComponent<ge::TransformComponent>(entity));
    // 重复移除不应崩溃
    registry.RemoveComponent<ge::TransformComponent>(entity);
}

TEST(RegistryTests, DestroyInvalidatesEntity)
{
    ge::Registry registry;
    const ge::Entity entity = registry.CreateEntity("Temp");
    ASSERT_TRUE(registry.IsValid(entity));

    registry.DestroyEntity(entity);
    EXPECT_FALSE(registry.IsValid(entity));
    EXPECT_EQ(registry.GetEntityCount(), 0u);

    // 对无效实体查询组件应返回 false / nullptr，而不是崩溃
    EXPECT_FALSE(registry.HasComponent<ge::NameComponent>(entity));
    EXPECT_EQ(registry.TryGetComponent<ge::NameComponent>(entity), nullptr);
}

TEST(RegistryTests, GetOrAddIsIdempotent)
{
    ge::Registry registry;
    const ge::Entity entity = registry.CreateEntity();

    auto& first = registry.GetOrAddComponent<ge::VelocityComponent>(entity);
    first.Linear = {1.0f, 0.0f, 0.0f};

    auto& second = registry.GetOrAddComponent<ge::VelocityComponent>(entity);
    EXPECT_EQ(&first, &second);
    EXPECT_EQ(second.Linear, glm::vec3(1.0f, 0.0f, 0.0f));
}

TEST(RegistryTests, ViewIteratesMatchingEntities)
{
    ge::Registry registry;
    const ge::Entity a = registry.CreateEntity("A");
    const ge::Entity b = registry.CreateEntity("B");
    registry.CreateEntity("C"); // 没有 Transform

    registry.AddComponent<ge::TransformComponent>(a);
    registry.AddComponent<ge::TransformComponent>(b);

    std::size_t count = 0;
    auto view = registry.View<ge::TransformComponent>();
    view.each([&count](ge::Entity, ge::TransformComponent&) { ++count; });

    EXPECT_EQ(count, 2u);
}

TEST(TransformSystemTests, ThousandEntitiesGetWorldMatrices)
{
    ge::Registry registry;

    constexpr int kCount = 1000;
    for (int i = 0; i < kCount; ++i)
    {
        const ge::Entity entity = registry.CreateEntity("E" + std::to_string(i));
        auto& transform = registry.AddComponent<ge::TransformComponent>(entity);
        transform.Position = {static_cast<float>(i), 0.0f, 0.0f};
        transform.Dirty = true;
    }

    ge::TransformSystem system;
    system.OnUpdate(registry, 0.016f);

    int verified = 0;
    auto view = registry.View<ge::TransformComponent>();
    view.each([&verified](ge::Entity, ge::TransformComponent& transform) {
        // 世界矩阵的平移分量应等于本地位置
        EXPECT_NEAR(transform.WorldMatrix[3][0], transform.Position.x, 1.0e-5f);
        EXPECT_NEAR(transform.WorldMatrix[3][1], transform.Position.y, 1.0e-5f);
        EXPECT_NEAR(transform.WorldMatrix[3][2], transform.Position.z, 1.0e-5f);
        ++verified;
    });

    EXPECT_EQ(verified, kCount);
}

TEST(TransformSystemTests, ChildWorldMatrixCombinesWithParent)
{
    ge::Registry registry;

    const ge::Entity parent = registry.CreateEntity("Parent");
    auto& parentTransform = registry.AddComponent<ge::TransformComponent>(parent);
    parentTransform.Position = {10.0f, 0.0f, 0.0f};
    parentTransform.Dirty = true;

    const ge::Entity child = registry.CreateEntity("Child");
    auto& childTransform = registry.AddComponent<ge::TransformComponent>(child);
    childTransform.Position = {0.0f, 0.0f, 5.0f};
    childTransform.Parent = parent;
    childTransform.Dirty = true;

    ge::TransformSystem system;
    system.OnUpdate(registry, 0.016f);

    const glm::vec3 worldPosition = registry.GetComponent<ge::TransformComponent>(child).GetWorldPosition();
    EXPECT_NEAR(worldPosition.x, 10.0f, 1.0e-5f);
    EXPECT_NEAR(worldPosition.y, 0.0f, 1.0e-5f);
    EXPECT_NEAR(worldPosition.z, 5.0f, 1.0e-5f);
}

TEST(TransformSystemTests, ParentRotationRotatesChildPosition)
{
    ge::Registry registry;

    const ge::Entity parent = registry.CreateEntity("Parent");
    auto& parentTransform = registry.AddComponent<ge::TransformComponent>(parent);
    parentTransform.Rotation = {0.0f, 90.0f, 0.0f}; // 绕 Y 轴 90 度
    parentTransform.Dirty = true;

    const ge::Entity child = registry.CreateEntity("Child");
    auto& childTransform = registry.AddComponent<ge::TransformComponent>(child);
    childTransform.Position = {0.0f, 0.0f, -1.0f}; // 父空间里朝 -Z
    childTransform.Parent = parent;
    childTransform.Dirty = true;

    ge::TransformSystem system;
    system.OnUpdate(registry, 0.016f);

    // 绕 Y 轴 +90 度后，-Z 方向变成 -X 方向
    const glm::vec3 worldPosition = registry.GetComponent<ge::TransformComponent>(child).GetWorldPosition();
    EXPECT_NEAR(worldPosition.x, -1.0f, 1.0e-4f);
    EXPECT_NEAR(worldPosition.y, 0.0f, 1.0e-5f);
    EXPECT_NEAR(worldPosition.z, 0.0f, 1.0e-4f);
}
