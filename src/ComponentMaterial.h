#pragma once

#include <cstdint>
#include <glm/glm.hpp>

#include "Component.h"

class ResourceTexture;

// Material del GameObject: una textura y un color difuso. La textura es un recurso del ResourceManager y
// cuenta referencias igual que la malla de ComponentMesh.
class ComponentMaterial : public Component
{
public:
    explicit ComponentMaterial(GameObject* owner) : Component(Type::Material, owner) {}
    ~ComponentMaterial() override;
    ComponentMaterial(const ComponentMaterial&) = delete;
    ComponentMaterial& operator=(const ComponentMaterial&) = delete;

    // Suelta la textura que tuviera y pide la del UID dado (0 = ninguna).
    void SetTexture(uint64_t uid);
    ResourceTexture* GetTexture() const { return texture; }
    uint64_t GetTextureUid() const;

    // Color difuso: multiplica la textura. Sin textura se dibuja este color liso, salvo que sea
    // blanco: entonces la checker (para ver las UV), como en la Entrega 1.
    glm::vec3 color = glm::vec3(1.0f);

    std::unique_ptr<Component> Clone(GameObject* newOwner) const override;
    bool Equals(const Component& other) const override;
    void Save(nlohmann::json& j) const override;
    void Load(const nlohmann::json& j) override;

private:
    ResourceTexture* texture = nullptr;   // pedida al ResourceManager (una referencia)
};
