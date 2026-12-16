#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <nlohmann/json_fwd.hpp>

#include "Component.h"
#include "ComponentCamera.h"
#include "ComponentMaterial.h"
#include "ComponentMesh.h"
#include "ComponentRotator.h"
#include "ComponentTransform.h"
#include "ResourceMesh.h"
#include "ResourceTexture.h"
#include "Uid.h"

// Nodo de la escena: un nombre, una lista de componentes y sus hijos.
//
// components[0] es siempre su ComponentTransform (el puntero transform apunta a el) y no se puede
// quitar; del resto hay como mucho uno de cada tipo. Cada GameObject es dueno de sus componentes y
// de sus hijos (unique_ptr), asi que borrar uno borra su rama entera y sus direcciones no cambian al
// anadir o quitar hermanos. parent no es dueno.
class GameObject
{
public:
    GameObject();
    GameObject(const GameObject&) = delete;
    GameObject& operator=(const GameObject&) = delete;

    uint64_t uid = 0;               // identificador estable (se serializa en lugar de punteros)
    std::string name;
    bool active = true;             // desactivado no se dibuja, ni el ni sus hijos (IsActiveInHierarchy)

    std::vector<std::unique_ptr<Component>> components;
    ComponentTransform* transform = nullptr;   // LOCAL, relativo al padre (= components[0])

    GameObject* parent = nullptr;
    std::vector<std::unique_ptr<GameObject>> children;

    // Derivados del transform: los recalcula Scene::UpdateTransforms.
    glm::mat4 worldMatrix{ 1.0f };
    glm::vec3 worldAabbMin{ 0.0f };   // sin malla: el punto de la posicion de mundo
    glm::vec3 worldAabbMax{ 0.0f };

    // Anade un componente nuevo del tipo dado y lo devuelve. Si ya tenia uno de ese tipo devuelve el
    // que habia (uno por tipo). El Transform no se crea: ya lo tiene.
    Component* CreateComponent(Component::Type type);
    // El componente del tipo dado, o nullptr si no tiene.
    Component* GetComponent(Component::Type type);
    const Component* GetComponent(Component::Type type) const;
    // Quita el componente del tipo dado (sus recursos se sueltan). El Transform no se puede quitar.
    void RemoveComponent(Component::Type type);

    // Logica de juego: actualiza sus componentes activos y luego sus hijos. Nada si esta desactivado.
    void Update(float dt);

    // Copia los datos de src (uid, nombre, active y componentes clonados), sin el arbol: Duplicate y
    // los snapshots del undo copian objetos asi y reconstruyen el arbol aparte.
    void CopyDataFrom(const GameObject& src);
    // true si tiene los mismos datos que other (lo que copia CopyDataFrom).
    bool SameData(const GameObject& other) const;

    // Serializacion (diapositiva Serializacion): el GameObject es un recipiente, guarda sus datos base (uid,
    // uid del padre, nombre, active) y la lista de sus componentes, y cada componente guarda los suyos. El
    // arbol no se guarda anidado: lo rehace SceneSerializer con el uid del padre.
    void Save(nlohmann::json& j) const;
    // Lee los datos y crea los componentes en un GameObject recien creado. Devuelve el uid del padre.
    uint64_t Load(const nlohmann::json& j);

    // La malla que cuenta para dibujar, el picking, el octree y los AABB: la del componente Mesh si
    // existe, esta activo y tiene malla. nullptr en cualquier otro caso.
    const ComponentMesh* ActiveMesh() const;
    bool HasMesh() const { return ActiveMesh() != nullptr; }

    // Textura con la que se dibuja: la del componente Material si existe y esta activo; 0 si no
    // (el renderer pone entonces la checker).
    GLuint ActiveTexture() const;
    // Color del componente Material si existe y esta activo; blanco si no.
    glm::vec3 ActiveColor() const;

    // true si el y todos sus antecesores estan activos.
    bool IsActiveInHierarchy() const;

    // true si ancestor es su padre, abuelo... (un objeto no es descendiente de si mismo).
    bool IsDescendantOf(const GameObject* ancestor) const;

    // Matriz de mundo calculada subiendo por los padres (no usa la cacheada).
    glm::mat4 ComputeWorldMatrix() const;

    // Recalcula worldMatrix y el AABB de mundo a partir de la matriz de mundo del padre.
    void UpdateWorld(const glm::mat4& parentWorld);

    void Draw(GLint uModelLoc) const;
};

// AABB de mundo que engloba las mallas del objeto y de toda su rama. Si ninguna tiene malla devuelve
// false y la caja es el punto de su posicion de mundo.
bool ComputeHierarchyAABB(const GameObject& go, glm::vec3& outMin, glm::vec3& outMax);
