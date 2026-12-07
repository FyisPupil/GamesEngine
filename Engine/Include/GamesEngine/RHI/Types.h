#pragma once
// =============================================================================
// RHI 公共类型
//
// 红线：这里不允许出现 GLuint / GLenum / VkBuffer / ID3D12Resource 等任何
// 具体图形 API 的类型，只允许「引擎自己的描述结构」。
// =============================================================================
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>

namespace ge
{
    class Window; // 只需要指针，不引入平台头
}

namespace ge::rhi
{
    class RHIFramebuffer;

    enum class GraphicsAPI : std::uint8_t
    {
        None = 0,
        OpenGL,
        Vulkan,
        D3D12
    };

    enum class BufferUsage : std::uint8_t
    {
        Vertex = 0,
        Index,
        Uniform
    };

    enum class ShaderStage : std::uint8_t
    {
        Vertex = 0,
        Fragment
    };

    enum class PrimitiveTopology : std::uint8_t
    {
        TriangleList = 0,
        TriangleStrip,
        LineList,
        PointList
    };

    enum class CullMode : std::uint8_t
    {
        None = 0,
        Back,
        Front
    };

    enum class BlendMode : std::uint8_t
    {
        Disabled = 0,
        AlphaBlend
    };

    enum class IndexFormat : std::uint8_t
    {
        UInt16 = 0,
        UInt32
    };

    enum class TextureFormat : std::uint8_t
    {
        RGBA8 = 0,
        RGBA8_SRGB,
        RGBA16F, // HDR 渲染目标
        Depth24
    };

    enum class FilterMode : std::uint8_t
    {
        Nearest = 0,
        Linear
    };

    enum class WrapMode : std::uint8_t
    {
        Repeat = 0,
        ClampToEdge,
        MirroredRepeat
    };

    struct Viewport
    {
        std::uint32_t X = 0;
        std::uint32_t Y = 0;
        std::uint32_t Width = 0;
        std::uint32_t Height = 0;
    };

    // 一个顶点属性：位置由 layout 中的 location 指定
    struct VertexAttribute
    {
        std::uint32_t Location = 0;
        std::uint32_t Components = 0; // 1~4
        std::uint32_t Offset = 0;     // 相对所在缓冲起始的字节偏移
        bool Normalized = false;
        // 0 = 逐顶点流（顶点缓冲），1 = 每实例流（实例缓冲）
        std::uint32_t BufferSlot = 0;
        bool PerInstance = false;     // 等价于 GL 的 attribute divisor = 1
    };

    struct VertexLayout
    {
        std::vector<VertexAttribute> Attributes;
        std::uint32_t Stride = 0;         // 逐顶点流的字节步长
        std::uint32_t InstanceStride = 0; // 每实例流的字节步长（有实例属性时必填）
    };

    struct BufferDesc
    {
        std::uint64_t Size = 0;
        BufferUsage Usage = BufferUsage::Vertex;
        bool Dynamic = false; // true 表示会频繁 Update
        const char* DebugName = nullptr;
    };

    struct ShaderDesc
    {
        // 阶段 05/06 用 GLSL 源码；阶段 11 换成 SPIR-V 字节码时再加字段
        std::string VertexSource;
        std::string FragmentSource;
        std::string DebugName;
    };

    struct TextureDesc
    {
        std::uint32_t Width = 0;
        std::uint32_t Height = 0;
        TextureFormat Format = TextureFormat::RGBA8;
        bool GenerateMipmaps = false;
        const char* DebugName = nullptr;
    };

    struct SamplerDesc
    {
        FilterMode MinFilter = FilterMode::Linear;
        FilterMode MagFilter = FilterMode::Linear;
        WrapMode WrapU = WrapMode::Repeat;
        WrapMode WrapV = WrapMode::Repeat;
        bool UseMipmaps = false; // true 时 MinFilter 走 mipmap 链
    };

    struct FramebufferDesc
    {
        std::uint32_t Width = 0;
        std::uint32_t Height = 0;
        bool HasColor = true;
        bool HasDepth = true;
        TextureFormat ColorFormat = TextureFormat::RGBA8;
        // true 时深度用纹理（可被采样，阴影贴图需要）；false 用 renderbuffer（更快）
        bool SampleableDepth = false;
        const char* DebugName = nullptr;
    };

    struct PipelineDesc
    {
        std::shared_ptr<class RHIShader> Shader;
        VertexLayout Layout;
        PrimitiveTopology Topology = PrimitiveTopology::TriangleList;
        CullMode Cull = CullMode::None;
        bool DepthTest = true;
        bool DepthWrite = true;
        BlendMode Blend = BlendMode::Disabled;
    };

    struct RenderPassDesc
    {
        // nullptr = 渲染到窗口默认帧缓冲；非空则渲染到离屏目标
        RHIFramebuffer* Target = nullptr;

        glm::vec4 ClearColor{0.07f, 0.08f, 0.10f, 1.0f};
        float ClearDepth = 1.0f;
        bool ClearColorEnabled = true;
        bool ClearDepthEnabled = true;
        Viewport ViewportSize{};
    };

    struct DeviceDesc
    {
        Window* TargetWindow = nullptr;
        bool VSync = true;
        const char* ApplicationName = "GamesEngine";
    };

    inline const char* ToString(GraphicsAPI api)
    {
        switch (api)
        {
        case GraphicsAPI::OpenGL: return "OpenGL";
        case GraphicsAPI::Vulkan: return "Vulkan";
        case GraphicsAPI::D3D12: return "D3D12";
        default: return "None";
        }
    }
}
