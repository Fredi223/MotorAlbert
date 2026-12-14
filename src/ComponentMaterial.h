#pragma once

#include <glm/glm.hpp>

#include "Component.h"
#include "TextureLoader.h"

// Material del GameObject: una textura (recurso compartido del ResourceManager) y un color difuso.
class ComponentMaterial : public Component
{
public:
    explicit ComponentMaterial(GameObject* owner) : Component(Type::Material, owner) {}

    TexturePtr texture;
    // Color difuso: multiplica la textura. Sin textura se dibuja este color liso, salvo que sea
    // blanco: entonces la checker (para ver las UV), como en la Entrega 1.
    glm::vec3 color = glm::vec3(1.0f);

    std::unique_ptr<Component> Clone(GameObject* newOwner) const override;
    bool Equals(const Component& other) const override;
};
