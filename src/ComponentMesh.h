#pragma once

#include <cstdint>

#include "Component.h"

class ResourceMesh;

// Malla que dibuja el GameObject. La malla es un recurso del ResourceManager: el componente cuenta como
// una referencia mientras la tiene (la pide en SetMesh y la suelta al cambiarla o al destruirse), asi
// que las copias (Duplicate, los snapshots del undo) tambien cuentan.
class ComponentMesh : public Component
{
public:
    enum NormalsMode { NM_UseGlobal = 0, NM_ForceOn, NM_ForceOff };

    explicit ComponentMesh(GameObject* owner) : Component(Type::Mesh, owner) {}
    ~ComponentMesh() override;
    // Copiarlo a mano (sin Clone) no pediria la malla otra vez: se prohibe.
    ComponentMesh(const ComponentMesh&) = delete;
    ComponentMesh& operator=(const ComponentMesh&) = delete;

    // Suelta la malla que tuviera y pide la del UID dado (0 = ninguna). Si no existe se queda sin malla.
    void SetMesh(uint64_t uid);
    ResourceMesh* GetMesh() const { return mesh; }
    uint64_t GetMeshUid() const;

    NormalsMode normalsMode = NM_UseGlobal;
    bool showFaceNormals = false;       // normales por cara (triangulo) de este objeto

    std::unique_ptr<Component> Clone(GameObject* newOwner) const override;
    bool Equals(const Component& other) const override;
    void Save(nlohmann::json& j) const override;
    void Load(const nlohmann::json& j) override;

private:
    ResourceMesh* mesh = nullptr;   // pedida al ResourceManager (una referencia)
};
