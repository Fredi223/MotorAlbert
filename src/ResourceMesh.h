#pragma once

#include "ModuleModelLoader.h"   // Mesh
#include "Resource.h"

// Malla importada (Library/Meshes/<uid>.mesh). Cargada, sus vertices estan en la GPU (data).
class ResourceMesh : public Resource
{
public:
    explicit ResourceMesh(uint64_t uid) : Resource(uid, Type::Mesh) {}

    bool LoadInMemory() override;
    void UnloadFromMemory() override;

    Mesh data;   // buffers de GPU y AABB local
};
