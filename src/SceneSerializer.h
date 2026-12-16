#pragma once
#include <filesystem>
#include <nlohmann/json_fwd.hpp>

class Scene;

// Guarda y carga la escena en JSON (archivos .scene en Assets/Scenes/).
//
// Formato: { "version": 2, "gameObjects": [ ... ] } con los objetos en preorden (cada padre antes que
// sus hijos). Cada objeto se guarda a si mismo (GameObject::Save): UID, UID del padre (0 = primer nivel),
// nombre, active y sus componentes, cada uno con sus datos (el Transform LOCAL, con la rotacion como
// cuaternion [x, y, z, w]). Las escenas v1 (rotacion en grados) se siguen leyendo.
// Las mallas y texturas se guardan por el UID de su recurso: al cargar se piden al ResourceManager, que
// las carga de Library/ si nadie las estaba usando. Nunca se guardan punteros.
//
// Lo usan File > Save/Open Scene y Play/Stop (guardar la escena en memoria y restaurarla).
namespace SceneSerializer
{
    nlohmann::json ToJson(const Scene& scene);

    // Sustituye el contenido de la escena por el del JSON y reconstruye el octree. Si el JSON no es una
    // escena valida devuelve false y la escena queda como estaba. Un recurso que ya no existe deja el
    // componente sin malla o sin textura (con un aviso en la consola), y no impide cargar el resto.
    bool FromJson(const nlohmann::json& data, Scene& scene);

    bool SaveToFile(const Scene& scene, const std::filesystem::path& file);
    bool LoadFromFile(const std::filesystem::path& file, Scene& scene);
}
