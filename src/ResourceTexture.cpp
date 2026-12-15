#include "ResourceTexture.h"

#include "TextureImporter.h"

bool ResourceTexture::LoadInMemory()
{
    TextureData data;
    if (!TextureImporter::Load(libraryPath, data)) return false;
    id = UploadTexture(data);
    width = data.width;
    height = data.height;
    format = data.format;
    return true;
}

void ResourceTexture::UnloadFromMemory()
{
    glDeleteTextures(1, &id);
    id = 0;
}
