#include "Texture.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

namespace {
    void checkResult(HRESULT result, const char* message) {
        if (FAILED(result)) {
            throw std::runtime_error(message);
        }
    }

    // Initialise COM for Windows Imaging Component.
    class ComInitialiser {
    public:
        ComInitialiser() {
            HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

            if (SUCCEEDED(result)) {
                shouldUninitialise = true;
            }
            else if (result != RPC_E_CHANGED_MODE) {
                throw std::runtime_error("Failed to initialise COM.");
            }
        }

        ~ComInitialiser() {
            if (shouldUninitialise) {
                CoUninitialize();
            }
        }

    private:
        bool shouldUninitialise = false;
    };

    void allocatePixels(
        std::vector<BYTE>& pixels,
        UINT width,
        UINT height
    ) {
        uint64_t byteCount = static_cast<uint64_t>(width) * height * 4;

        if (width == 0 || height == 0 || byteCount > std::numeric_limits<UINT>::max()) {
            throw std::runtime_error("Invalid or oversized texture dimensions.");
        }

        pixels.resize(static_cast<size_t>(byteCount));
    }
}

GLuint loadEmbeddedTexture(const aiTexture& texture) {
    UINT width = 0;
    UINT height = 0;

    std::vector<BYTE> pixels;

    if (texture.mHeight == 0) {
        // Compressed embedded image, normally PNG or JPEG.
        ComInitialiser com;

        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;

        checkResult(
            CoCreateInstance(
                CLSID_WICImagingFactory,
                nullptr,
                CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(factory.GetAddressOf())
            ),
            "Failed to create WIC imaging factory."
        );

        checkResult(
            factory->CreateStream(stream.GetAddressOf()),
            "Failed to create WIC stream."
        );

        checkResult(
            stream->InitializeFromMemory(
                reinterpret_cast<BYTE*>(texture.pcData),
                texture.mWidth
            ),
            "Failed to read embedded texture memory."
        );

        checkResult(
            factory->CreateDecoderFromStream(
                stream.Get(),
                nullptr,
                WICDecodeMetadataCacheOnLoad,
                decoder.GetAddressOf()
            ),
            "Failed to decode embedded image."
        );

        checkResult(
            decoder->GetFrame(0, frame.GetAddressOf()),
            "Failed to read image frame."
        );

        checkResult(
            frame->GetSize(&width, &height),
            "Failed to read texture dimensions."
        );

        allocatePixels(pixels, width, height);

        checkResult(
            factory->CreateFormatConverter(
                converter.GetAddressOf()
            ),
            "Failed to create image format converter."
        );

        checkResult(
            converter->Initialize(
                frame.Get(),
                GUID_WICPixelFormat32bppRGBA,
                WICBitmapDitherTypeNone,
                nullptr,
                0.0,
                WICBitmapPaletteTypeCustom
            ),
            "Failed to convert image to RGBA."
        );

        checkResult(
            converter->CopyPixels(
                nullptr,
                width * 4,
                static_cast<UINT>(pixels.size()),
                pixels.data()
            ),
            "Failed to copy image pixels."
        );
    }
    else {
        // Uncompressed Assimp texture containing aiTexel pixels.
        width = texture.mWidth;
        height = texture.mHeight;

        allocatePixels(pixels, width, height);

        for (size_t i = 0; i < pixels.size() / 4; ++i) {
            const aiTexel& texel = texture.pcData[i];

            pixels[i * 4 + 0] = texel.r;
            pixels[i * 4 + 1] = texel.g;
            pixels[i * 4 + 2] = texel.b;
            pixels[i * 4 + 3] = texel.a;
        }
    }

    // Upload the decoded pixels to GPU memory.
    GLuint textureID = 0;
    glGenTextures(1, &textureID);

    if (textureID == 0) {
        throw std::runtime_error("Failed to create OpenGL texture.");
    }

    glBindTexture(GL_TEXTURE_2D, textureID);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        static_cast<GLsizei>(width),
        static_cast<GLsizei>(height),
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        pixels.data()
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_REPEAT
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_REPEAT
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR_MIPMAP_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    glGenerateMipmap(GL_TEXTURE_2D);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);

    return textureID;
}
