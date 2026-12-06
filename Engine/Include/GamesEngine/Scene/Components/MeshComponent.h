#pragma once
// =============================================================================
// MeshComponent：网格引用（阶段 04 只存路径与句柄，阶段 08 由 AssetManager 解析）
// 注意：RenderHandle 是后端无关的 64 位句柄，不放 GLuint / VkBuffer。
// =============================================================================
#include <cstdint>
#include <string>

namespace ge
{
    struct MeshComponent
    {
        std::string SourcePath;     // 模型文件路径（.obj/.fbx/.gltf）
        std::uint32_t MeshIndex = 0;   // 一个文件内的第几个子网格
        std::uint32_t MaterialSlot = 0;

        bool Visible = true;
        bool CastShadow = true;

        // 渲染后端填充的 GPU 资源句柄（0 表示尚未上传）
        std::uint64_t RenderHandle = 0;
    };
}
