#pragma once

#include <cstdint>
#include <string>

// Recurso del motor: algo importado en Library/ (una malla, una textura, un modelo) que se carga en
// memoria solo mientras alguien lo usa. Lo crea y lo guarda el ResourceManager, que es el unico que
// lo carga y lo descarga:
//   - RequestResource(uid): referenceCount + 1. Al pasar de 0 a 1 se carga (LoadInMemory).
//   - ReleaseResource(uid): referenceCount - 1. Al pasar de 1 a 0 se descarga (UnloadFromMemory).
// Asi cada recurso esta una sola vez en memoria aunque lo usen muchos componentes.
class Resource
{
public:
    enum class Type { Mesh, Texture, Model };

    Resource(uint64_t uid, Type type) : uid(uid), type(type) {}
    virtual ~Resource() = default;

    bool IsLoadedToMemory() const { return loaded; }

    // Leen el archivo de Library (y lo suben a la GPU) / lo sueltan. Solo las llama el ResourceManager.
    virtual bool LoadInMemory() = 0;
    virtual void UnloadFromMemory() = 0;

    static const char* TypeName(Type type);

    const uint64_t uid;
    const Type type;
    std::string name;            // para mostrar (los de un FBX: "archivo.fbx/malla")
    std::string assetPath;       // relativa a Assets/, con '/'; vacia en los internos (primitivas)
    std::string libraryPath;     // absoluta, UTF-8
    unsigned int referenceCount = 0;   // componentes (de la escena, del undo...) que lo usan
    bool loaded = false;
};
