#include "GLDevice.h"

// 不让 GLFW 引入系统 <GL/gl.h>：GL 函数一律走 GLLoader
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "GLBuffer.h"
#include "GLCommandBuffer.h"
#include "GLFramebuffer.h"
#include "GLLoader.h"
#include "GLPipeline.h"
#include "GLSampler.h"
#include "GLShader.h"
#include "GLTexture.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    GLDevice::GLDevice(const DeviceDesc& desc)
    {
        if (glfwGetCurrentContext() == nullptr)
        {
            GE_CORE_ERROR("GLDevice：当前线程没有 OpenGL 上下文");
            return;
        }

        if (!gl::Load(reinterpret_cast<void* (*)(const char*)>(glfwGetProcAddress)))
        {
            GE_CORE_ERROR("GLDevice：OpenGL 函数加载失败");
            return;
        }

        const auto* version = reinterpret_cast<const char*>(gl::GetString(gl::GL_VERSION));
        const auto* renderer = reinterpret_cast<const char*>(gl::GetString(gl::GL_RENDERER));
        const auto* vendor = reinterpret_cast<const char*>(gl::GetString(gl::GL_VENDOR));
        const auto* glsl = reinterpret_cast<const char*>(gl::GetString(gl::GL_SHADING_LANGUAGE_VERSION));

        m_AdapterName = renderer != nullptr ? renderer : "Unknown GPU";
        m_Valid = true;

        GE_CORE_INFO("RHI 设备：{0}", GetBackendName());
        GE_CORE_INFO("  版本  : {0}", version != nullptr ? version : "?");
        GE_CORE_INFO("  厂商  : {0}", vendor != nullptr ? vendor : "?");
        GE_CORE_INFO("  渲染器: {0}", m_AdapterName);
        GE_CORE_INFO("  GLSL  : {0}", glsl != nullptr ? glsl : "?");
        GE_CORE_INFO("  GL 函数: {0}/{1}", gl::GetLoadedCount(), gl::GetFunctionCount());

        if (!desc.VSync)
        {
            glfwSwapInterval(0);
        }
    }

    GLDevice::~GLDevice() = default;

    std::unique_ptr<RHIBuffer> GLDevice::CreateBuffer(const BufferDesc& desc, const void* initialData)
    {
        return std::make_unique<GLBuffer>(desc, initialData);
    }

    std::unique_ptr<RHIShader> GLDevice::CreateShader(const ShaderDesc& desc)
    {
        return std::make_unique<GLShader>(desc);
    }

    std::unique_ptr<RHIPipeline> GLDevice::CreatePipeline(const PipelineDesc& desc)
    {
        return std::make_unique<GLPipeline>(desc);
    }

    std::unique_ptr<RHICommandBuffer> GLDevice::CreateCommandBuffer()
    {
        return std::make_unique<GLCommandBuffer>();
    }

    std::unique_ptr<RHITexture> GLDevice::CreateTexture(const TextureDesc& desc, const void* initialData)
    {
        return std::make_unique<GLTexture>(desc, initialData);
    }

    std::unique_ptr<RHISampler> GLDevice::CreateSampler(const SamplerDesc& desc)
    {
        return std::make_unique<GLSampler>(desc);
    }

    std::unique_ptr<RHIFramebuffer> GLDevice::CreateFramebuffer(const FramebufferDesc& desc)
    {
        return std::make_unique<GLFramebuffer>(desc);
    }

    bool GLDevice::ReadPixels(RHIFramebuffer* framebuffer,
                              std::uint32_t width,
                              std::uint32_t height,
                              std::vector<std::uint8_t>& out)
    {
        auto* glFramebuffer = dynamic_cast<GLFramebuffer*>(framebuffer);

        std::uint32_t readWidth = width;
        std::uint32_t readHeight = height;
        if (glFramebuffer != nullptr)
        {
            readWidth = glFramebuffer->GetWidth();
            readHeight = glFramebuffer->GetHeight();
        }

        if (readWidth == 0 || readHeight == 0)
        {
            GE_CORE_ERROR("ReadPixels：尺寸非法 {0}x{1}", readWidth, readHeight);
            return false;
        }

        gl::BindFramebuffer(gl::GL_FRAMEBUFFER, glFramebuffer != nullptr ? glFramebuffer->GetHandle() : 0);
        gl::PixelStorei(gl::GL_PACK_ALIGNMENT, 1);

        out.resize(static_cast<std::size_t>(readWidth) * readHeight * 4u);
        gl::ReadPixels(0, 0,
                       static_cast<gl::GLsizei>(readWidth),
                       static_cast<gl::GLsizei>(readHeight),
                       gl::GL_RGBA,
                       gl::GL_UNSIGNED_BYTE,
                       out.data());

        if (glFramebuffer != nullptr)
        {
            gl::BindFramebuffer(gl::GL_FRAMEBUFFER, 0);
        }

        const unsigned int error = gl::GetError();
        if (error != 0)
        {
            GE_CORE_ERROR("ReadPixels：glGetError = 0x{0:x}", error);
            return false;
        }
        return true;
    }

    void GLDevice::WaitIdle()
    {
        if (gl::Finish != nullptr)
        {
            gl::Finish();
        }
    }

    void GLDevice::BeginFrame()
    {
        // 阶段 05/06：交换由 Platform 层（glfwSwapBuffers）负责，这里只留扩展点
    }

    void GLDevice::EndFrame()
    {
    }
}
