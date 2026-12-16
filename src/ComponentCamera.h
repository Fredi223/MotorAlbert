#pragma once

#include <glm/glm.hpp>

#include "Component.h"

// Parametros de proyeccion de una camara. La usan las camaras de juego (un GameObject con este
// componente: mira hacia su -Z local, con +Y arriba) y la camara del editor (Camera::lens, sin owner).
class ComponentCamera : public Component
{
public:
    explicit ComponentCamera(GameObject* owner) : Component(Type::Camera, owner) {}

    float fovDeg = 60.0f;               // FOV vertical
    float nearPlane = 0.1f;
    float farPlane = 100.0f;
    // El frustum culling usa esta camara en lugar de la del editor (como mucho una en la escena):
    // asi se ve desde la camara del editor que se descarta lo que queda fuera de ella.
    bool cullingCamera = false;

    glm::mat4 GetProjection(float aspect) const;

    std::unique_ptr<Component> Clone(GameObject* newOwner) const override;
    bool Equals(const Component& other) const override;
    void Save(nlohmann::json& j) const override;
    void Load(const nlohmann::json& j) override;
};
