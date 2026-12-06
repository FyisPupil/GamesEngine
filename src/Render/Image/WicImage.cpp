#define NOMINMAX
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include "WicImage.h"

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <limits>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace
{
    using Microsoft::WRL::ComPtr;

    // Keeps COM usable for the whole process: several unrelated systems (window icons,
    // screenshots, texture loading) can call in from different places.
    struct ComScope
    {
        bool owns = false;

        ComScope()
        {
            const HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            owns = SUCCEEDED(result);
        }

        ~ComScope()
        {
            if (owns)
            {
                CoUninitialize();
            }
        }
    };

    ComPtr<IWICImagingFactory> createFactory()
    {
        ComPtr<IWICImagingFactory> factory;
        const HRESULT result = CoCreateInstance(
            CLSID_WICImagingFactory,
            nullptr,
            CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&factory));
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not create the Windows Imaging Component factory\n";
            return nullptr;
        }
        return factory;
    }
}

namespace fy::image
{
    bool decodePng(const std::filesystem::path& path, Image& outImage)
    {
        ComScope comScope;
        ComPtr<IWICImagingFactory> factory = createFactory();
        if (!factory)
        {
            return false;
        }

        ComPtr<IWICBitmapDecoder> decoder;
        HRESULT result = factory->CreateDecoderFromFilename(
            path.c_str(),
            nullptr,
            GENERIC_READ,
            WICDecodeMetadataCacheOnLoad,
            &decoder);
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not open " << path.string()
                      << " (HRESULT 0x" << std::hex << result << std::dec << ")\n";
            return false;
        }

        ComPtr<IWICBitmapFrameDecode> frame;
        result = decoder->GetFrame(0, &frame);
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not read the PNG frame\n";
            return false;
        }

        UINT width = 0;
        UINT height = 0;
        result = frame->GetSize(&width, &height);
        if (FAILED(result) || width == 0 || height == 0 ||
            width > static_cast<UINT>(std::numeric_limits<int>::max()) ||
            height > static_cast<UINT>(std::numeric_limits<int>::max()) ||
            width > std::numeric_limits<UINT>::max() / 4 ||
            height > std::numeric_limits<UINT>::max() / (width * 4))
        {
            std::cerr << "[Image] PNG has invalid or unsupported dimensions\n";
            return false;
        }

        ComPtr<IWICFormatConverter> converter;
        result = factory->CreateFormatConverter(&converter);
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not create a PNG pixel converter\n";
            return false;
        }
        result = converter->Initialize(
            frame.Get(),
            GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone,
            nullptr,
            0.0,
            WICBitmapPaletteTypeCustom);
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not convert the PNG to RGBA pixels\n";
            return false;
        }

        outImage.width = width;
        outImage.height = height;
        outImage.rgba.resize(static_cast<std::size_t>(width) * height * 4u);
        result = converter->CopyPixels(
            nullptr,
            width * 4u,
            static_cast<UINT>(outImage.rgba.size()),
            outImage.rgba.data());
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not decode PNG pixel data\n";
            return false;
        }
        return true;
    }

    bool encodePng(const std::filesystem::path& path, const Image& image, bool flipY)
    {
        if (image.empty())
        {
            std::cerr << "[Image] Refusing to write an empty image\n";
            return false;
        }

        ComScope comScope;
        ComPtr<IWICImagingFactory> factory = createFactory();
        if (!factory)
        {
            return false;
        }

        ComPtr<IWICStream> stream;
        HRESULT result = factory->CreateStream(&stream);
        if (SUCCEEDED(result))
        {
            result = stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE);
        }
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not open " << path.string() << " for writing\n";
            return false;
        }

        ComPtr<IWICBitmapEncoder> encoder;
        result = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
        if (SUCCEEDED(result))
        {
            result = encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache);
        }
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not create the PNG encoder\n";
            return false;
        }

        ComPtr<IWICBitmapFrameEncode> frame;
        ComPtr<IPropertyBag2> properties;
        result = encoder->CreateNewFrame(&frame, &properties);
        if (SUCCEEDED(result))
        {
            result = frame->Initialize(properties.Get());
        }
        if (SUCCEEDED(result))
        {
            result = frame->SetSize(image.width, image.height);
        }

        // The PNG encoder only accepts 32bppBGRA here, so the rows are swizzled while
        // (optionally) flipping them for the bottom-up source.
        const std::size_t stride = image.stride();
        std::vector<std::uint8_t> converted(image.rgba.size());
        for (unsigned row = 0; row < image.height; ++row)
        {
            const std::uint8_t* source = image.rgba.data() +
                static_cast<std::size_t>(flipY ? image.height - 1u - row : row) * stride;
            std::uint8_t* destination = converted.data() + static_cast<std::size_t>(row) * stride;
            for (unsigned x = 0; x < image.width; ++x)
            {
                destination[x * 4u + 0u] = source[x * 4u + 2u];
                destination[x * 4u + 1u] = source[x * 4u + 1u];
                destination[x * 4u + 2u] = source[x * 4u + 0u];
                destination[x * 4u + 3u] = source[x * 4u + 3u];
            }
        }

        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
        if (SUCCEEDED(result))
        {
            result = frame->SetPixelFormat(&format);
        }
        if (FAILED(result) || !IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA))
        {
            std::cerr << "[Image] The PNG encoder refused the BGRA pixel format\n";
            return false;
        }

        if (SUCCEEDED(result))
        {
            result = frame->WritePixels(
                image.height,
                static_cast<UINT>(stride),
                static_cast<UINT>(converted.size()),
                converted.data());
        }

        if (SUCCEEDED(result))
        {
            result = frame->Commit();
        }
        if (SUCCEEDED(result))
        {
            result = encoder->Commit();
        }
        if (FAILED(result))
        {
            std::cerr << "[Image] Could not write " << path.string()
                      << " (HRESULT 0x" << std::hex << result << std::dec << ")\n";
            return false;
        }
        return true;
    }
}
