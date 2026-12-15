#include "TextureImporter.h"

#include <algorithm>
#include <cctype>

#include "BinaryFile.h"
#include "DdsLoader.h"
#include "Logger.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace
{
    constexpr uint32_t TEX_MAGIC = FileMagic("ATEX");

    // flipVertically: el volteo en Y para OpenGL (origen abajo); el flip Y del usuario lo deshace.
    bool DecodeRaw(const std::string& utf8Path, TextureData& out, bool flipVertically)
    {
        std::vector<uint8_t> bytes;
        if (!ReadWholeFile(utf8Path, bytes))
        {
            Console::LogError("Textura: no se pudo abrir %s", utf8Path.c_str());
            return false;
        }

        std::string lower = utf8Path;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (lower.ends_with(".dds"))
            return DecodeDDS(bytes, utf8Path, out, flipVertically);

        // Se fuerza RGBA (4 canales) porque una imagen de 1 o 2 canales (grises), o de 3 con ancho no
        // multiplo de 4, se subiria con un formato o una alineacion que no le corresponde.
        stbi_set_flip_vertically_on_load(flipVertically);
        int w = 0, h = 0, channels = 0;
        unsigned char* img = stbi_load_from_memory(bytes.data(), int(bytes.size()), &w, &h, &channels, 4);
        if (!img)
        {
            Console::LogError("stb_image: no se pudo cargar la textura %s (%s)", utf8Path.c_str(), stbi_failure_reason());
            return false;
        }
        out.format = TextureData::Format::RGBA8;
        out.width = uint32_t(w);
        out.height = uint32_t(h);
        out.mips.assign(1, std::vector<uint8_t>(img, img + size_t(w) * h * 4));
        stbi_image_free(img);

        Console::LogInfo("stb_image: textura decodificada %s (%dx%d, %d canales)", utf8Path.c_str(), w, h, channels);
        return true;
    }

    // Voltea en horizontal un nivel RGBA8, en el sitio.
    void FlipRGBA8X(std::vector<uint8_t>& px, uint32_t w, uint32_t h)
    {
        const size_t row = size_t(w) * 4;
        for (uint32_t y = 0; y < h; ++y)
            for (uint32_t x = 0; x < w / 2; ++x)
            {
                const auto a = px.begin() + y * row + x * 4;
                std::swap_ranges(a, a + 4, px.begin() + y * row + (w - 1 - x) * 4);
            }
    }
}

bool TextureImporter::Import(const std::string& utf8Path, TextureData& out, const TextureImportOptions& options)
{
    // El flip Y se hace al decodificar: es no voltear (stb_image y DDS ya voltean para OpenGL).
    if (!DecodeRaw(utf8Path, out, !options.flipY)) return false;
    out.sampler = options.sampler;
    if (!options.flipX) return true;

    // En horizontal, los bloques DXT habria que reordenarlos por dentro: no compensa.
    if (out.format != TextureData::Format::RGBA8)
    {
        Console::LogInfo("Textura: el flip X no se aplica a los DDS comprimidos (DXT): %s", utf8Path.c_str());
        return true;
    }
    uint32_t w = out.width, h = out.height;
    for (auto& mip : out.mips)
    {
        FlipRGBA8X(mip, w, h);
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
    }
    return true;
}

bool TextureImporter::Save(const std::string& utf8Path, const TextureData& data)
{
    BinaryWriter w;
    w.Put(TEX_MAGIC);
    w.Put(TEX_FORMAT_VERSION);
    w.Put(data.format);
    w.Put(data.width);
    w.Put(data.height);
    w.Put(data.sampler.filter);
    w.Put(data.sampler.wrapS);
    w.Put(data.sampler.wrapT);
    w.Put(uint32_t(data.mips.size()));
    for (const auto& mip : data.mips) w.PutArray(mip);
    return w.SaveTo(utf8Path);
}

bool TextureImporter::Load(const std::string& utf8Path, TextureData& out)
{
    BinaryReader r;
    if (!r.Load(utf8Path) || !r.Header(TEX_MAGIC, TEX_FORMAT_VERSION)) return false;   // un .tex v1 se reimporta
    out.format = r.Get<TextureData::Format>();
    out.width = r.Get<uint32_t>();
    out.height = r.Get<uint32_t>();
    out.sampler.filter = r.Get<TextureFilter>();
    out.sampler.wrapS = r.Get<TextureWrap>();
    out.sampler.wrapT = r.Get<TextureWrap>();
    const uint32_t mipCount = r.Get<uint32_t>();
    if (!r.ok || mipCount == 0 || mipCount > 16 || out.width == 0 || out.height == 0 ||
        out.width > 16384 || out.height > 16384 || uint32_t(out.format) > uint32_t(TextureData::Format::DXT5) ||
        uint32_t(out.sampler.filter) > uint32_t(TextureFilter::Nearest) ||
        uint32_t(out.sampler.wrapS) > uint32_t(TextureWrap::Mirrored) || uint32_t(out.sampler.wrapT) > uint32_t(TextureWrap::Mirrored))
        return false;

    out.mips.resize(mipCount);
    for (auto& mip : out.mips) r.GetArray(mip);
    if (!r.ok) return false;

    // Cada nivel tiene que traer todos sus bytes: glTexImage2D leeria w*h*4 aunque el archivo traiga menos.
    uint32_t w = out.width, h = out.height;
    for (const auto& mip : out.mips)
    {
        const size_t blockBytes = out.format == TextureData::Format::DXT1 ? 8 : 16;
        const size_t expected = out.format == TextureData::Format::RGBA8
            ? size_t(w) * h * 4
            : size_t(std::max(1u, (w + 3) / 4)) * std::max(1u, (h + 3) / 4) * blockBytes;
        if (mip.size() != expected) return false;
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
    }
    return true;
}
