#include <gtest/gtest.h>

#include "GamesEngine/Renderer/MaterialKey.h"
#include "GamesEngine/Scene/Components/MaterialComponent.h"

TEST(MaterialKeyTests, IdenticalMaterialsProduceSameKey)
{
    ge::MaterialComponent a;
    ge::MaterialComponent b;

    EXPECT_EQ(ge::ComputeMaterialKey(a), ge::ComputeMaterialKey(b));

    a.Albedo = {0.2f, 0.4f, 0.6f, 1.0f};
    a.Metallic = 0.7f;
    a.Roughness = 0.3f;
    b = a;
    EXPECT_EQ(ge::ComputeMaterialKey(a), ge::ComputeMaterialKey(b));
}

TEST(MaterialKeyTests, DifferentAlbedoDiffers)
{
    ge::MaterialComponent a;
    ge::MaterialComponent b;
    b.Albedo = {0.9f, 0.1f, 0.1f, 1.0f};

    EXPECT_NE(ge::ComputeMaterialKey(a), ge::ComputeMaterialKey(b));
}

TEST(MaterialKeyTests, DifferentMetallicOrRoughnessDiffers)
{
    ge::MaterialComponent base;
    ge::MaterialComponent metallic = base;
    metallic.Metallic = 0.9f;

    ge::MaterialComponent rough = base;
    rough.Roughness = 0.95f;

    EXPECT_NE(ge::ComputeMaterialKey(base), ge::ComputeMaterialKey(metallic));
    EXPECT_NE(ge::ComputeMaterialKey(base), ge::ComputeMaterialKey(rough));
}

TEST(MaterialKeyTests, EmissiveAndUvSettingsAffectKey)
{
    ge::MaterialComponent base;

    ge::MaterialComponent emissive = base;
    emissive.Emissive = {1.0f, 0.0f, 0.0f};
    emissive.EmissiveStrength = 2.0f;

    ge::MaterialComponent uv = base;
    uv.UvScale = {2.0f, 2.0f};
    uv.UvOffset = {0.5f, 0.0f};

    EXPECT_NE(ge::ComputeMaterialKey(base), ge::ComputeMaterialKey(emissive));
    EXPECT_NE(ge::ComputeMaterialKey(base), ge::ComputeMaterialKey(uv));
}

TEST(MaterialKeyTests, ShaderPathSeparatesBuckets)
{
    ge::MaterialComponent a;
    ge::MaterialComponent b;
    b.ShaderPath = "shaders/custom.glsl";

    EXPECT_NE(ge::ComputeMaterialKey(a), ge::ComputeMaterialKey(b));
}

TEST(MaterialKeyTests, ManyRandomMaterialsStayNearlyUnique)
{
    // 只做一个粗粒度检查：不同参数应该产生不同键（FNV 碰撞极少见）
    std::uint64_t seen[64] = {};
    for (int i = 0; i < 64; ++i)
    {
        ge::MaterialComponent material;
        material.Albedo = {static_cast<float>(i) / 64.0f, 0.5f, 1.0f - static_cast<float>(i) / 64.0f, 1.0f};
        material.Roughness = 0.1f + static_cast<float>(i) * 0.01f;
        seen[i] = ge::ComputeMaterialKey(material);
    }

    for (int i = 0; i < 64; ++i)
    {
        for (int j = i + 1; j < 64; ++j)
        {
            EXPECT_NE(seen[i], seen[j]) << "i=" << i << " j=" << j;
        }
    }
}
