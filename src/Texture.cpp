#include "Texture.h"

#include <algorithm>

#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif

static GLint GlWrapMode(TextureWrap w)
{
    if (w == TextureWrap::Clamp) return GL_CLAMP_TO_EDGE;
    if (w == TextureWrap::Mirrored) return GL_MIRRORED_REPEAT;
    return GL_REPEAT;
}

void ApplySampler(GLuint texture, const TextureSampler& sampler)
{
    GLint minF = GL_LINEAR_MIPMAP_LINEAR, magF = GL_LINEAR;
    if (sampler.filter == TextureFilter::Linear) minF = GL_LINEAR;
    else if (sampler.filter == TextureFilter::Nearest) minF = magF = GL_NEAREST;
    glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, minF);
    glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, magF);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GlWrapMode(sampler.wrapS));
    glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GlWrapMode(sampler.wrapT));
}

GLuint UploadTexture(const TextureData& data)
{
    if (data.mips.empty() || data.width == 0 || data.height == 0) return 0;

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    GLenum compressedFormat = 0;
    switch (data.format)
    {
    case TextureData::Format::DXT1: compressedFormat = GL_COMPRESSED_RGBA_S3TC_DXT1_EXT; break;
    case TextureData::Format::DXT3: compressedFormat = GL_COMPRESSED_RGBA_S3TC_DXT3_EXT; break;
    case TextureData::Format::DXT5: compressedFormat = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT; break;
    default: break;
    }

    uint32_t w = data.width, h = data.height;
    for (size_t level = 0; level < data.mips.size(); ++level)
    {
        const std::vector<uint8_t>& mip = data.mips[level];
        if (compressedFormat)
            glCompressedTexImage2D(GL_TEXTURE_2D, GLint(level), compressedFormat, GLsizei(w), GLsizei(h), 0, GLsizei(mip.size()), mip.data());
        else
            glTexImage2D(GL_TEXTURE_2D, GLint(level), GL_RGBA, GLsizei(w), GLsizei(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, mip.data());
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    // Sin comprimir y con un solo nivel: se generan los mipmaps. Si no, MAX_LEVEL deja la textura
    // completa con los niveles que hay (un filtro con mipmaps no pide niveles que no existen).
    if (!compressedFormat && data.mips.size() == 1)
        glGenerateMipmap(GL_TEXTURE_2D);
    else
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, GLint(data.mips.size() - 1));
    glBindTexture(GL_TEXTURE_2D, 0);
    ApplySampler(tex, data.sampler);
    return tex;
}
