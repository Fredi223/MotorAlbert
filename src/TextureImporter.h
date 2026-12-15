#pragma once

#include <cstdint>
#include <string>

#include "Texture.h"   // TextureData, TextureImportOptions

// Importador de texturas (diapositiva Custom File Format): imagen -> TextureData -> Library/Textures/<uid>.tex.
// stb_image (PNG/JPG/TGA/BMP) y el lector de DDS solo aparecen en Import.
//
//   .tex: "ATEX", version, formato, ancho, alto, filtro, wrap S y T, niveles (tamano + bytes)

// Version de los .tex. La 2 anade el sampler (filtro y wrap, opciones de importado). El .meta de la
// textura tambien la guarda ("format") para reimportar los .tex v1 con el mismo UID.
constexpr uint32_t TEX_FORMAT_VERSION = 2;

namespace TextureImporter
{
    // Decodifica una imagen segun su extension: PNG/JPG/TGA/BMP con stb_image (siempre a RGBA) y DDS con
    // DdsLoader. Aplica los flips de las opciones (no a los DXT) y copia su sampler. false si falla; el
    // motivo se escribe en la Consola.
    bool Import(const std::string& utf8Path, TextureData& out, const TextureImportOptions& options = {});

    bool Save(const std::string& utf8Path, const TextureData& data);
    bool Load(const std::string& utf8Path, TextureData& out);
}
