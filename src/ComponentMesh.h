#pragma once

#include "Component.h"
#include "ModuleModelLoader.h"

// Malla que dibuja el GameObject. La malla es un recurso compartido (ResourceManager) y lleva su AABB local.
class ComponentMesh : public Component
{
public:
    enum NormalsMode { NM_UseGlobal = 0, NM_ForceOn, NM_ForceOff };

    explicit ComponentMesh(GameObject* owner) : Component(Type::Mesh, owner) {}

    MeshPtr mesh;
    NormalsMode normalsMode = NM_UseGlobal;
    bool showFaceNormals = false;       // normales por cara (triangulo) de este objeto

    std::unique_ptr<Component> Clone(GameObject* newOwner) const override;
    bool Equals(const Component& other) const override;
};
