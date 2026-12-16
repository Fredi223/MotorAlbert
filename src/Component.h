#pragma once

#include <memory>
#include <string>
#include <nlohmann/json_fwd.hpp>

class GameObject;

// Base de los componentes de un GameObject (patron Component, como en Unity). Cada GameObject tiene
// siempre un ComponentTransform (el primero de su lista) y, como mucho, uno de cada uno de los demas.
//
// Los componentes son datos y logica del motor y no saben dibujarse en el editor: la UI de cada tipo
// esta en PanelInspector.cpp, asi el motor no depende de ImGui.
class Component
{
public:
    enum class Type { Transform, Mesh, Material, Camera, Rotator, Count };

    Component(Type type, GameObject* owner) : type(type), owner(owner) {}
    virtual ~Component() = default;

    virtual void Enable() { active = true; }
    virtual void Disable() { active = false; }
    // Logica de juego: GameObject::Update la llama durante Play si el componente esta activo.
    virtual void Update(float /*dt*/) {}

    // Copia de este componente para otro GameObject (Duplicate y el undo copian objetos enteros).
    virtual std::unique_ptr<Component> Clone(GameObject* newOwner) const = 0;
    // true si tiene los mismos datos que other, que es del mismo tipo (lo comprueba quien llama).
    // El undo lo usa para saber si la escena ha cambiado.
    virtual bool Equals(const Component& other) const = 0;

    // Serializacion (diapositiva Serializacion): cada componente guarda y lee sus propios datos. El tipo y
    // "enabled" los escribe GameObject::Save, que llama a estas. Load parte de un componente recien creado
    // y deja los valores por defecto en lo que falte.
    virtual void Save(nlohmann::json& j) const = 0;
    virtual void Load(const nlohmann::json& j) = 0;

    static const char* TypeName(Type type);
    // Inversa de TypeName. Type::Count si el nombre no es de ningun tipo.
    static Type TypeFromName(const std::string& name);

    const Type type;
    bool active = true;
    GameObject* owner;   // no es dueno: el GameObject es dueno de sus componentes
};
