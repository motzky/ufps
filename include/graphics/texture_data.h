#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "utils/data_buffer.h"

namespace ufps
{
    enum class TextureFormat
    {
        R,
        RGB,
        SRGB,
        RGBA,
        SRGBA,
        R16F,
        RG16F,
        RGB16F,
        RGBA16F,
        RGBA32F,
        DEPTH24,
        BC5U,
        BC7,
        BC7_SRGB,
    };

    struct TextureData
    {
        std::uint32_t width;
        std::uint32_t height;
        TextureFormat format;
        std::optional<DataBuffer> data;
        bool is_compressed;
    };

    inline auto to_string(TextureFormat obj) -> std::string
    {
        switch (obj)
        {
            using enum TextureFormat;
        case R:
            return "R";
        case RG16F:
            return "RG16F";
        case R16F:
            return "R16F";
        case RGB:
            return "RGB";
        case SRGB:
            return "RGB";
        case RGBA:
            return "RGB";
        case SRGBA:
            return "SRGBA";
        case RGB16F:
            return "RGB16F";
        case RGBA16F:
            return "RGBA16F";
        case RGBA32F:
            return "RGBA32F";
        case DEPTH24:
            return "DEPTH24";
        case BC5U:
            return "BC5";
        case BC7:
            return "BC7";
        case BC7_SRGB:
            return "BC7_SRGB";
        default:
            return "unknown";
        }
    }

}