#include "SceneSerializer.h"

#include <fstream>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>

#include "JsonHelpers.h"
#include "Logger.h"
#include "ResourceManager.h"
#include "Scene.h"

using json = nlohmann::json;

namespace
{
    // Version 2: cada GameObject guarda "active" y su lista de componentes, con el Transform como uno mas
    // y la rotacion como cuaternion [x, y, z, w]. La version 1 (rotacion en grados, "hidden" y el transform
    // fuera de la lista) se sigue leyendo: se convierte a la 2 antes de cargarla.
    constexpr int SCENE_VERSION = 2;

    // Un GameObject de una escena v1 escrito como en la v2.
    json UpgradeFromV1(const json& old)
    {
        json go = old;
        go["active"] = !old.value("hidden", false);
        go.erase("hidden");
        go.erase("transform");

        const json t = old.value("transform", json::object());
        ComponentTransform converted(nullptr);
        converted.SetEulerDegrees(Vec3FromJson(t.value("rotation", json()), glm::vec3(0.0f)));
        json transform;
        transform["type"] = Component::TypeName(Component::Type::Transform);
        transform["enabled"] = true;
        transform["position"] = t.value("position", Vec3ToJson(glm::vec3(0.0f)));
        transform["rotation"] = QuatToJson(converted.rotation);
        transform["scale"] = t.value("scale", Vec3ToJson(glm::vec3(1.0f)));

        // Los demas componentes guardan lo mismo que en la v1.
        json components = json::array({ transform });
        for (const json& c : old.value("components", json::array()))
            components.push_back(c);
        go["components"] = components;
        return go;
    }
}

json SceneSerializer::ToJson(const Scene& scene)
{
    std::vector<GameObject*> all;
    scene.GetAllObjects(all);   // en preorden: al cargar, cada padre existe antes que sus hijos
    json objects = json::array();
    for (const GameObject* go : all)
    {
        json j;
        go->Save(j);
        objects.push_back(j);
    }
    return { { "version", SCENE_VERSION }, { "gameObjects", objects } };
}

bool SceneSerializer::FromJson(const json& data, Scene& scene)
{
    // Primero se construyen los objetos aparte; la escena solo se toca si todo el JSON es valido.
    // Asi tambien se reutilizan los recursos que la escena actual ya tiene cargados (no se descargan
    // y se vuelven a cargar).
    struct Loaded { std::unique_ptr<GameObject> go; uint64_t parentUid; };
    std::vector<Loaded> loaded;
    try
    {
        if (!data.is_object() || !data.contains("gameObjects")) throw std::runtime_error("no es una escena");
        const int version = data.value("version", 0);
        if (version != 1 && version != SCENE_VERSION) throw std::runtime_error("version " + std::to_string(version) + " no soportada");
        if (version == 1) Console::LogInfo("Escena en formato v1: se convierte (se guardara como v%d)", SCENE_VERSION);

        std::unordered_set<uint64_t> usedUids;
        for (const json& j : data.at("gameObjects"))
        {
            auto go = std::make_unique<GameObject>();
            const uint64_t parentUid = go->Load(version == 1 ? UpgradeFromV1(j) : j);
            // UID 0 (la raiz) o repetido: el objeto se carga con uno nuevo.
            if (go->uid == 0 || !usedUids.insert(go->uid).second)
            {
                go->uid = GenerateUID();
                usedUids.insert(go->uid);
                Console::LogError("Escena: %s tenia un UID invalido o repetido (se le asigna otro)", go->name.c_str());
            }
            loaded.push_back({ std::move(go), parentUid });
        }
    }
    catch (const std::exception& e)
    {
        Console::LogError("No se pudo cargar la escena: %s", e.what());
        return false;
    }

    // Reconstruir el arbol. Preorden: el padre de cada objeto ya esta colocado cuando llega el objeto.
    scene.Clear();
    std::unordered_map<uint64_t, GameObject*> byUid{ { 0, &scene.root } };
    for (Loaded& item : loaded)
    {
        auto parentIt = byUid.find(item.parentUid);
        if (parentIt == byUid.end())
        {
            Console::LogError("Escena: el padre de %s no existe (queda en el primer nivel)", item.go->name.c_str());
            parentIt = byUid.find(0);
        }
        GameObject* parent = parentIt->second;
        item.go->parent = parent;
        byUid[item.go->uid] = item.go.get();
        parent->children.push_back(std::move(item.go));
    }
    scene.RebuildOctree();   // tambien actualiza las matrices de mundo
    scene.structureDirty = false;
    return true;
}

bool SceneSerializer::SaveToFile(const Scene& scene, const std::filesystem::path& file)
{
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary);
    if (!out)
    {
        Console::LogError("No se pudo escribir la escena: %s", ResourceManager::PathToUtf8(file).c_str());
        return false;
    }
    out << ToJson(scene).dump(2);
    return static_cast<bool>(out);
}

bool SceneSerializer::LoadFromFile(const std::filesystem::path& file, Scene& scene)
{
    std::ifstream in(file, std::ios::binary);
    if (!in)
    {
        Console::LogError("No se pudo abrir la escena: %s", ResourceManager::PathToUtf8(file).c_str());
        return false;
    }
    const json data = json::parse(in, nullptr, false);   // sin excepciones: un archivo roto da discarded
    if (data.is_discarded())
    {
        Console::LogError("La escena no es un JSON valido: %s", ResourceManager::PathToUtf8(file).c_str());
        return false;
    }
    return FromJson(data, scene);
}
