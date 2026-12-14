#include "ComponentCamera.h"

#include <glm/gtc/matrix_transform.hpp>

glm::mat4 ComponentCamera::GetProjection(float aspect) const
{
    return glm::perspective(glm::radians(fovDeg), aspect, nearPlane, farPlane);
}

std::unique_ptr<Component> ComponentCamera::Clone(GameObject* newOwner) const
{
    auto copy = std::make_unique<ComponentCamera>(*this);
    copy->owner = newOwner;
    return copy;
}

bool ComponentCamera::Equals(const Component& other) const
{
    const auto& o = static_cast<const ComponentCamera&>(other);
    return active == o.active && fovDeg == o.fovDeg && nearPlane == o.nearPlane && farPlane == o.farPlane
        && cullingCamera == o.cullingCamera;
}
