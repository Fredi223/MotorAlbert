#pragma once

#include "LibraryFormat.h"   // ModelNodeData
#include "Resource.h"

// Modelo importado (Library/Models/<uid>.model): el arbol de nodos con los UIDs de sus mallas y
// texturas. Solo esta en memoria mientras se instancia (Scene::InstantiateModel lo pide y lo suelta).
class ResourceModel : public Resource
{
public:
    explicit ResourceModel(uint64_t uid) : Resource(uid, Type::Model) {}

    bool LoadInMemory() override;
    void UnloadFromMemory() override;

    ModelNodeData root;
};
