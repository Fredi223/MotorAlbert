#include "ComponentMaterial.h"

std::unique_ptr<Component> ComponentMaterial::Clone(GameObject* newOwner) const
{
    auto copy = std::make_unique<ComponentMaterial>(*this);   // la copia comparte la textura
    copy->owner = newOwner;
    return copy;
}

bool ComponentMaterial::Equals(const Component& other) const
{
    const auto& o = static_cast<const ComponentMaterial&>(other);
    return active == o.active && texture == o.texture && color == o.color;
}
