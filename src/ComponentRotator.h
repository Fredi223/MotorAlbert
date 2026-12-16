#pragma once

#include <glm/glm.hpp>

#include "Component.h"

// Comportamiento de juego minimo: gira el objeto (su rotacion LOCAL) a velocidad constante. Solo se
// mueve durante la simulacion (Play), con el tiempo de juego: sirve para ver que Play/Pause/Stop
// funcionan y que Stop devuelve la escena a su estado inicial.
class ComponentRotator : public Component
{
public:
    explicit ComponentRotator(GameObject* owner) : Component(Type::Rotator, owner) {}

    glm::vec3 degreesPerSecond = glm::vec3(0.0f, 90.0f, 0.0f);   // por eje local (X, Y, Z)

    void Update(float dt) override;

    std::unique_ptr<Component> Clone(GameObject* newOwner) const override;
    bool Equals(const Component& other) const override;
    void Save(nlohmann::json& j) const override;
    void Load(const nlohmann::json& j) override;
};
