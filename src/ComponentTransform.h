#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "Component.h"

// Transform LOCAL de un GameObject (relativo a su padre): posicion, rotacion y escala por separado,
// que se juntan en una matriz al dibujar. La rotacion es un cuaternion (sin gimbal lock); el
// Inspector la ensena en grados con GetEulerDegrees/SetEulerDegrees, como Unity.
class ComponentTransform : public Component
{
public:
    explicit ComponentTransform(GameObject* owner) : Component(Type::Transform, owner) {}

    glm::vec3 position = glm::vec3(0.0f);
    glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);   // identidad (w, x, y, z)
    glm::vec3 scale = glm::vec3(1.0f);

    // Matriz local = traslacion * rotacion * escala.
    glm::mat4 GetMatrix() const;

    // Inversa de GetMatrix: descompone una matriz TRS en posicion, rotacion y escala. Si la matriz
    // tiene cizalla (padre con escala no uniforme y un hijo girado) se pierde: TRS no la representa.
    void SetFromMatrix(const glm::mat4& m);

    // Angulos de Euler en grados (X, Y, Z), aplicados como yaw (Y), pitch (X) y roll (Z).
    glm::vec3 GetEulerDegrees() const;
    void SetEulerDegrees(const glm::vec3& degrees);

    void Reset();

    std::unique_ptr<Component> Clone(GameObject* newOwner) const override;
    bool Equals(const Component& other) const override;
    void Save(nlohmann::json& j) const override;
    void Load(const nlohmann::json& j) override;
};
