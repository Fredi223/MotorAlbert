#include "ComponentMesh.h"

std::unique_ptr<Component> ComponentMesh::Clone(GameObject* newOwner) const
{
    auto copy = std::make_unique<ComponentMesh>(*this);   // la copia comparte la malla
    copy->owner = newOwner;
    return copy;
}

bool ComponentMesh::Equals(const Component& other) const
{
    const auto& o = static_cast<const ComponentMesh&>(other);
    return active == o.active && mesh == o.mesh && normalsMode == o.normalsMode && showFaceNormals == o.showFaceNormals;
}
