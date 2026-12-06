// =============================================================================
// OpenGL RHI 离屏集成测试
//
// 不依赖窗口可见性：创建一个隐藏窗口拿到 GL 4.5 上下文，把内容渲染到
// 离屏 framebuffer，再用 ReadPixels 读回像素做断言。
//
// 覆盖点：
//   1. 帧缓冲 + 清屏
//   2. 管线 + 顶点缓冲 + glDrawArrays
//   3. 纹理上传 + 采样器 + UV + 索引绘制
//   4. 深度测试的遮挡顺序
// =============================================================================
#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Platform/Window.h"
#include "GamesEngine/RHI/BackendFactory.h"
#include "GamesEngine/RHI/RHIDevice.h"
#include "OpenGLBackend.h"

namespace
{
    struct Pixel
    {
        int R = 0;
        int G = 0;
        int B = 0;
        int A = 0;
    };

    std::shared_ptr<ge::rhi::RHIShader> MakeShader(ge::rhi::RHIDevice& device,
                                                  const char* vertexSource,
                                                  const char* fragmentSource,
                                                  const char* debugName)
    {
        ge::rhi::ShaderDesc desc;
        desc.VertexSource = vertexSource;
        desc.FragmentSource = fragmentSource;
        desc.DebugName = debugName;
        return device.CreateShader(desc);
    }

    class OpenGLRHITest : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            ge::Log::Init("RHI-Tests");

            ge::WindowProps props;
            props.Title = "RHI Offscreen Test";
            props.Width = 64;
            props.Height = 64;
            props.Visible = false;
            props.VSync = false;

            m_Window = ge::Window::Create(props);
            ASSERT_NE(m_Window, nullptr);

            ge::rhi::RegisterOpenGLBackend();

            ge::rhi::DeviceDesc deviceDesc;
            deviceDesc.TargetWindow = m_Window.get();
            deviceDesc.VSync = false;

            m_Device = ge::rhi::CreateDevice(ge::rhi::GraphicsAPI::OpenGL, deviceDesc);
            if (!m_Device)
            {
                GTEST_SKIP() << "当前环境无法创建 OpenGL 设备（缺少 GPU 驱动？）";
            }
        }

        void TearDown() override
        {
            if (m_Device)
            {
                m_Device->WaitIdle();
            }
            m_Framebuffer.reset();
            m_Device.reset();
            m_Window.reset();
            ge::Log::Shutdown();
        }

        void CreateFramebuffer(std::uint32_t size)
        {
            ge::rhi::FramebufferDesc desc;
            desc.Width = size;
            desc.Height = size;
            desc.HasColor = true;
            desc.HasDepth = true;
            desc.DebugName = "TestTarget";
            m_Framebuffer = m_Device->CreateFramebuffer(desc);
            ASSERT_NE(m_Framebuffer, nullptr);
            ASSERT_TRUE(m_Framebuffer->IsValid());
        }

        Pixel ReadPixel(std::uint32_t x, std::uint32_t y)
        {
            std::vector<std::uint8_t> pixels;
            if (!m_Device->ReadPixels(m_Framebuffer.get(), 0, 0, pixels))
            {
                ADD_FAILURE() << "ReadPixels 失败";
                return {};
            }

            const std::uint32_t width = m_Framebuffer->GetWidth();
            const std::size_t index = (static_cast<std::size_t>(y) * width + x) * 4u;
            if (index + 3 >= pixels.size())
            {
                ADD_FAILURE() << "像素坐标越界";
                return {};
            }

            return {pixels[index + 0], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
        }

        std::unique_ptr<ge::Window> m_Window;
        std::unique_ptr<ge::rhi::RHIDevice> m_Device;
        std::unique_ptr<ge::rhi::RHIFramebuffer> m_Framebuffer;
    };

    // 覆盖全屏的三角形（比 quad 少两个顶点，且能避免对角线插值问题）
    const float kFullscreenTriangle[9] = {
        -1.0f, -1.0f, 0.0f,
        3.0f,  -1.0f, 0.0f,
        -1.0f, 3.0f,  0.0f,
    };

    const char* kPositionOnlyVertexShader = R"(#version 450 core
layout(location = 0) in vec3 aPosition;
void main() { gl_Position = vec4(aPosition, 1.0); }
)";

    const char* kSolidColorFragmentShader = R"(#version 450 core
uniform vec4 uColor;
out vec4 FragColor;
void main() { FragColor = uColor; }
)";

    void ExpectPixelNear(const Pixel& pixel, int r, int g, int b, int tolerance = 3)
    {
        EXPECT_NEAR(pixel.R, r, tolerance) << "R";
        EXPECT_NEAR(pixel.G, g, tolerance) << "G";
        EXPECT_NEAR(pixel.B, b, tolerance) << "B";
    }
}

// -----------------------------------------------------------------------------
// 1. 帧缓冲 + 清屏
// -----------------------------------------------------------------------------
TEST_F(OpenGLRHITest, ClearColorIsReadBackFromFramebuffer)
{
    CreateFramebuffer(32);

    auto commandBuffer = m_Device->CreateCommandBuffer();
    ASSERT_NE(commandBuffer, nullptr);

    ge::rhi::RenderPassDesc pass;
    pass.Target = m_Framebuffer.get();
    pass.ClearColor = {1.0f, 0.0f, 0.0f, 1.0f};

    m_Device->BeginFrame();
    commandBuffer->Begin();
    commandBuffer->BeginRenderPass(pass);
    commandBuffer->EndRenderPass();
    commandBuffer->End();
    m_Device->EndFrame();

    ExpectPixelNear(ReadPixel(16, 16), 255, 0, 0);
}

// -----------------------------------------------------------------------------
// 2. 管线 + 顶点缓冲 + Draw
// -----------------------------------------------------------------------------
TEST_F(OpenGLRHITest, SolidTriangleRendersWithPipelineAndVertexBuffer)
{
    CreateFramebuffer(32);

    auto shader = MakeShader(*m_Device, kPositionOnlyVertexShader, kSolidColorFragmentShader, "SolidTriangle");
    ASSERT_TRUE(shader->IsValid());

    ge::rhi::BufferDesc vertexDesc;
    vertexDesc.Size = sizeof(kFullscreenTriangle);
    vertexDesc.Usage = ge::rhi::BufferUsage::Vertex;
    auto vertexBuffer = m_Device->CreateBuffer(vertexDesc, kFullscreenTriangle);
    ASSERT_NE(vertexBuffer, nullptr);

    ge::rhi::PipelineDesc pipelineDesc;
    pipelineDesc.Shader = shader;
    pipelineDesc.Layout.Stride = 3 * sizeof(float);
    pipelineDesc.Layout.Attributes = {{0, 3, 0, false}};
    pipelineDesc.DepthTest = false;
    pipelineDesc.DepthWrite = false;
    auto pipeline = m_Device->CreatePipeline(pipelineDesc);
    ASSERT_NE(pipeline, nullptr);
    ASSERT_TRUE(pipeline->IsValid());

    auto commandBuffer = m_Device->CreateCommandBuffer();

    ge::rhi::RenderPassDesc pass;
    pass.Target = m_Framebuffer.get();
    pass.ClearColor = {0.0f, 0.0f, 0.0f, 1.0f};

    m_Device->BeginFrame();
    commandBuffer->Begin();
    commandBuffer->BeginRenderPass(pass);
    commandBuffer->SetPipeline(pipeline.get());
    commandBuffer->SetUniform("uColor", glm::vec4(0.25f, 0.5f, 0.75f, 1.0f));
    commandBuffer->BindVertexBuffer(vertexBuffer.get());
    commandBuffer->Draw(3);
    commandBuffer->EndRenderPass();
    commandBuffer->End();
    m_Device->EndFrame();

    // 0.25*255=63.75, 0.5*255=127.5, 0.75*255=191.25
    ExpectPixelNear(ReadPixel(16, 16), 64, 128, 191);
}

// -----------------------------------------------------------------------------
// 3. 纹理 + 采样器 + UV + 索引绘制
// -----------------------------------------------------------------------------
TEST_F(OpenGLRHITest, TexturedQuadWithIndexBufferSamplesCorrectQuadrants)
{
    CreateFramebuffer(32);

    // 2x2 纹理；GL 的纹理原点在左下，所以第一行数据是「底部」
    const std::uint8_t texels[16] = {
        255, 0,   0,   255, // (u=0,v=0) 左下 红
        0,   255, 0,   255, // (u=1,v=0) 右下 绿
        0,   0,   255, 255, // (u=0,v=1) 左上 蓝
        255, 255, 255, 255, // (u=1,v=1) 右上 白
    };

    ge::rhi::TextureDesc textureDesc;
    textureDesc.Width = 2;
    textureDesc.Height = 2;
    textureDesc.Format = ge::rhi::TextureFormat::RGBA8; // 线性格式，便于精确断言
    textureDesc.DebugName = "Quadrants";
    auto texture = m_Device->CreateTexture(textureDesc, texels);
    ASSERT_NE(texture, nullptr);

    ge::rhi::SamplerDesc samplerDesc;
    samplerDesc.MinFilter = ge::rhi::FilterMode::Nearest;
    samplerDesc.MagFilter = ge::rhi::FilterMode::Nearest;
    samplerDesc.WrapU = ge::rhi::WrapMode::ClampToEdge;
    samplerDesc.WrapV = ge::rhi::WrapMode::ClampToEdge;
    auto sampler = m_Device->CreateSampler(samplerDesc);
    ASSERT_NE(sampler, nullptr);

    // 全屏 quad：位置 + uv，索引绘制
    const float vertices[20] = {
        -1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
        1.0f,  -1.0f, 0.0f, 1.0f, 0.0f,
        1.0f,  1.0f,  0.0f, 1.0f, 1.0f,
        -1.0f, 1.0f,  0.0f, 0.0f, 1.0f,
    };
    const std::uint32_t indices[6] = {0, 1, 2, 0, 2, 3};

    ge::rhi::BufferDesc vertexDesc;
    vertexDesc.Size = sizeof(vertices);
    vertexDesc.Usage = ge::rhi::BufferUsage::Vertex;
    auto vertexBuffer = m_Device->CreateBuffer(vertexDesc, vertices);

    ge::rhi::BufferDesc indexDesc;
    indexDesc.Size = sizeof(indices);
    indexDesc.Usage = ge::rhi::BufferUsage::Index;
    auto indexBuffer = m_Device->CreateBuffer(indexDesc, indices);

    const char* vertexSource = R"(#version 450 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aUv;
out vec2 vUv;
void main() { vUv = aUv; gl_Position = vec4(aPosition, 1.0); }
)";
    const char* fragmentSource = R"(#version 450 core
in vec2 vUv;
uniform sampler2D uTexture;
out vec4 FragColor;
void main() { FragColor = texture(uTexture, vUv); }
)";

    auto shader = MakeShader(*m_Device, vertexSource, fragmentSource, "TexturedQuad");
    ASSERT_TRUE(shader->IsValid());

    ge::rhi::PipelineDesc pipelineDesc;
    pipelineDesc.Shader = shader;
    pipelineDesc.Layout.Stride = 5 * sizeof(float);
    pipelineDesc.Layout.Attributes = {
        {0, 3, 0, false},
        {1, 2, 3 * sizeof(float), false},
    };
    pipelineDesc.DepthTest = false;
    pipelineDesc.DepthWrite = false;
    auto pipeline = m_Device->CreatePipeline(pipelineDesc);
    ASSERT_TRUE(pipeline->IsValid());

    auto commandBuffer = m_Device->CreateCommandBuffer();

    ge::rhi::RenderPassDesc pass;
    pass.Target = m_Framebuffer.get();
    pass.ClearColor = {0.0f, 0.0f, 0.0f, 1.0f};

    m_Device->BeginFrame();
    commandBuffer->Begin();
    commandBuffer->BeginRenderPass(pass);
    commandBuffer->SetPipeline(pipeline.get());
    commandBuffer->BindTexture(0, texture.get());
    commandBuffer->BindSampler(0, sampler.get());
    commandBuffer->SetUniform("uTexture", 0);
    commandBuffer->BindVertexBuffer(vertexBuffer.get());
    commandBuffer->BindIndexBuffer(indexBuffer.get(), ge::rhi::IndexFormat::UInt32);
    commandBuffer->DrawIndexed(6);
    commandBuffer->EndRenderPass();
    commandBuffer->End();
    m_Device->EndFrame();

    // 采样点取每个象限中心（避开 0.5 边界的双线性过渡）
    ExpectPixelNear(ReadPixel(8, 8), 255, 0, 0);     // 左下：红
    ExpectPixelNear(ReadPixel(24, 8), 0, 255, 0);    // 右下：绿
    ExpectPixelNear(ReadPixel(8, 24), 0, 0, 255);    // 左上：蓝
    ExpectPixelNear(ReadPixel(24, 24), 255, 255, 255); // 右上：白
}

// -----------------------------------------------------------------------------
// 4. 深度测试：后画的远处三角形不能覆盖近处
// -----------------------------------------------------------------------------
TEST_F(OpenGLRHITest, DepthTestRejectsFartherGeometryRegardlessOfDrawOrder)
{
    CreateFramebuffer(32);

    // 同一块屏幕区域、不同深度：z=0.5 远，z=0.0 近，z=0.9 更远
    const float vertices[27] = {
        -1.0f, -1.0f, 0.5f, 3.0f, -1.0f, 0.5f, -1.0f, 3.0f, 0.5f,
        -1.0f, -1.0f, 0.0f, 3.0f, -1.0f, 0.0f, -1.0f, 3.0f, 0.0f,
        -1.0f, -1.0f, 0.9f, 3.0f, -1.0f, 0.9f, -1.0f, 3.0f, 0.9f,
    };

    ge::rhi::BufferDesc vertexDesc;
    vertexDesc.Size = sizeof(vertices);
    vertexDesc.Usage = ge::rhi::BufferUsage::Vertex;
    auto vertexBuffer = m_Device->CreateBuffer(vertexDesc, vertices);

    auto shader = MakeShader(*m_Device, kPositionOnlyVertexShader, kSolidColorFragmentShader, "DepthTest");
    ASSERT_TRUE(shader->IsValid());

    ge::rhi::PipelineDesc pipelineDesc;
    pipelineDesc.Shader = shader;
    pipelineDesc.Layout.Stride = 3 * sizeof(float);
    pipelineDesc.Layout.Attributes = {{0, 3, 0, false}};
    pipelineDesc.DepthTest = true;
    pipelineDesc.DepthWrite = true;
    auto pipeline = m_Device->CreatePipeline(pipelineDesc);
    ASSERT_TRUE(pipeline->IsValid());

    auto commandBuffer = m_Device->CreateCommandBuffer();

    ge::rhi::RenderPassDesc pass;
    pass.Target = m_Framebuffer.get();
    pass.ClearColor = {0.0f, 0.0f, 0.0f, 1.0f};

    m_Device->BeginFrame();
    commandBuffer->Begin();
    commandBuffer->BeginRenderPass(pass);
    commandBuffer->SetPipeline(pipeline.get());
    commandBuffer->BindVertexBuffer(vertexBuffer.get());

    commandBuffer->SetUniform("uColor", glm::vec4(1.0f, 0.0f, 0.0f, 1.0f)); // 远：红
    commandBuffer->Draw(3, 0);

    commandBuffer->SetUniform("uColor", glm::vec4(0.0f, 1.0f, 0.0f, 1.0f)); // 近：绿
    commandBuffer->Draw(3, 3);

    commandBuffer->SetUniform("uColor", glm::vec4(0.0f, 0.0f, 1.0f, 1.0f)); // 更远：蓝（应被深度拒绝）
    commandBuffer->Draw(3, 6);

    commandBuffer->EndRenderPass();
    commandBuffer->End();
    m_Device->EndFrame();

    ExpectPixelNear(ReadPixel(16, 16), 0, 255, 0);
}
