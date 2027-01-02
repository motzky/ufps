#include "graphics/texture.h"

#include <ranges>
#include <span>
#include <string>

#include "graphics/opengl.h"
#include "graphics/sampler.h"
#include "graphics/texture_data.h"
#include "log.h"
#include "utils/auto_release.h"
#include "utils/exception.h"
#include "utils/formatter.h"

namespace
{
    auto to_opengl(ufps::TextureFormat format, bool include_size) -> ::GLenum
    {
        switch (format)
        {
            using enum ufps::TextureFormat;
        case R:
            return include_size ? GL_R8 : GL_RED;
        case RGB:
            return include_size ? GL_RGB8 : GL_RGB;
        case SRGB:
            return include_size ? GL_SRGB8 : GL_RGB;
        case RGBA:
            return include_size ? GL_RGBA8 : GL_RGBA;
        case SRGBA:
            return include_size ? GL_SRGB8_ALPHA8 : GL_RGBA;
        case R16F:
            return include_size ? GL_R16F : GL_R;
        case RG16F:
            return include_size ? GL_RG16F : GL_RG;
        case RGB16F:
            return include_size ? GL_RGB16F : GL_RGB;
        case RGBA16F:
            return include_size ? GL_RGBA16F : GL_RGBA;
        case RGBA32F:
            return include_size ? GL_RGBA32F : GL_RGBA;
        case DEPTH24:
            return GL_DEPTH_COMPONENT24;
        case BC5U:
            return GL_COMPRESSED_RG_RGTC2;
        case BC7:
            return GL_COMPRESSED_RGBA_BPTC_UNORM;
        case BC7_SRGB:
            return GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM;
        default:
            throw ufps::Exception("unknown texture format: {}", format);
        }
    }
}

namespace ufps
{
    Texture::Texture(const std::vector<TextureData> &textures, const std::string &name, const Sampler &sampler)
        : Texture{std::span<const TextureData>(std::ranges::cbegin(textures), std::ranges::cend(textures)), name, sampler}
    {
    }

    Texture::Texture(std::span<const TextureData> textures, const std::string &name, const Sampler &sampler)
        : _handle{0u, [](auto t)
                  { ::glDeleteTextures(1u, &t); }},
          _bindless_handle{},
          _name{name},
          _width{textures.front().width},
          _height{textures.front().height}
    {
        const auto mip_count = std::ranges::size(textures);

        log::debug("mip count: {}, width {}, height {}", mip_count, _width, _height);

        ::glCreateTextures(GL_TEXTURE_2D, 1, &_handle);
        ::glObjectLabel(GL_TEXTURE, _handle, name.length(), name.data());

        ::glTextureStorage2D(_handle, mip_count, to_opengl(textures.front().format, true), _width, _height);

        for (const auto &[index, texture] : std::views::enumerate(textures))
        {
            if (const auto &data = texture.data; data)
            {
                if (texture.is_compressed)
                {
                    const auto size = ((texture.width + 3u) / 4u) * ((texture.height + 3u) / 4u) * 16u;
                    ::glCompressedTextureSubImage2D(_handle, index, 0, 0, texture.width, texture.height, to_opengl(texture.format, false), size, data->data());
                }
                else
                {
                    auto type = texture.format == TextureFormat::RG16F || texture.format == TextureFormat::RGB16F || texture.format == TextureFormat::RGBA16F ? GL_FLOAT : GL_UNSIGNED_BYTE;
                    ::glTextureSubImage2D(_handle, index, 0, 0, texture.width, texture.height, to_opengl(texture.format, false), type, data->data());
                }
            }
        }
        _bindless_handle = ::glGetTextureSamplerHandleARB(_handle, sampler.native_handle());
        ::glMakeTextureHandleResitentARB(_bindless_handle);
    }

    Texture::~Texture()
    {
        if (_handle)
        {
            ::glMakeTextureHandleNonResitentARB(_bindless_handle);
        }
    }

    auto Texture::bindless_handle() const -> ::GLuint64
    {
        return _bindless_handle;
    }

    auto Texture::native_handle() const -> ::GLuint
    {
        return _handle;
    }

    auto Texture::name() const -> std::string
    {
        return _name;
    }

    auto Texture::width() const -> std::uint32_t
    {
        return _width;
    }
    auto Texture::height() const -> std::uint32_t
    {
        return _height;
    }

}