#include "ComponentTransform.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/euler_angles.hpp>

#include "JsonHelpers.h"

glm::mat4 ComponentTransform::GetMatrix() const
{
    glm::mat4 mat = glm::translate(glm::mat4(1.0f), position);
    mat = mat * glm::mat4_cast(rotation);
    mat = glm::scale(mat, scale);
    return mat;
}

void ComponentTransform::SetFromMatrix(const glm::mat4& m)
{
    position = glm::vec3(m[3]);

    glm::vec3 axes[3] = { glm::vec3(m[0]), glm::vec3(m[1]), glm::vec3(m[2]) };
    for (int i = 0; i < 3; ++i)
        scale[i] = glm::max(glm::length(axes[i]), 1e-6f);

    // Una matriz con determinante negativo es un espejo: se guarda como escala X negativa.
    if (glm::dot(glm::cross(axes[0], axes[1]), axes[2]) < 0.0f)
        scale.x = -scale.x;

    // Sin la escala, los ejes forman la matriz de rotacion.
    glm::mat3 rot;
    for (int i = 0; i < 3; ++i)
        rot[i] = axes[i] / scale[i];
    rotation = glm::normalize(glm::quat_cast(rot));
}

glm::vec3 ComponentTransform::GetEulerDegrees() const
{
    float yaw = 0.0f, pitch = 0.0f, roll = 0.0f;
    glm::extractEulerAngleYXZ(glm::mat4_cast(rotation), yaw, pitch, roll);
    return glm::degrees(glm::vec3(pitch, yaw, roll));
}

void ComponentTransform::SetEulerDegrees(const glm::vec3& degrees)
{
    const glm::vec3 r = glm::radians(degrees);
    rotation = glm::normalize(glm::quat_cast(glm::eulerAngleYXZ(r.y, r.x, r.z)));
}

void ComponentTransform::Reset()
{
    position = glm::vec3(0.0f);
    rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    scale = glm::vec3(1.0f);
}

std::unique_ptr<Component> ComponentTransform::Clone(GameObject* newOwner) const
{
    auto copy = std::make_unique<ComponentTransform>(*this);
    copy->owner = newOwner;
    return copy;
}

bool ComponentTransform::Equals(const Component& other) const
{
    const auto& o = static_cast<const ComponentTransform&>(other);
    return active == o.active && position == o.position && rotation == o.rotation && scale == o.scale;
}

void ComponentTransform::Save(nlohmann::json& j) const
{
    j["position"] = Vec3ToJson(position);
    j["rotation"] = QuatToJson(rotation);   // [x, y, z, w]
    j["scale"] = Vec3ToJson(scale);
}

void ComponentTransform::Load(const nlohmann::json& j)
{
    position = Vec3FromJson(j.value("position", nlohmann::json()), glm::vec3(0.0f));
    rotation = QuatFromJson(j.value("rotation", nlohmann::json()), glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
    scale = Vec3FromJson(j.value("scale", nlohmann::json()), glm::vec3(1.0f));
}
