#pragma once

#include <glad/glad.h>

#include "Resource.h"
#include "TextureLoader.h"   // TextureData

// Textura importada (Library/Textures/<uid>.tex). Cargada, esta en la GPU con el id de GL id.
class ResourceTexture : public Resource
{
public:
    explicit ResourceTexture(uint64_t uid) : Resource(uid, Type::Texture) {}

    bool LoadInMemory() override;
    void UnloadFromMemory() override;

    GLuint id = 0;
    uint32_t width = 0, height = 0;
    TextureData::Format format = TextureData::Format::RGBA8;
};
