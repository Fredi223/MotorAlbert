#include "ResourceManager.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <vector>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <nlohmann/json.hpp>

#include "Logger.h"
#include "Primitives.h"
#include "ResourceMesh.h"
#include "ResourceModel.h"
#include "ResourceTexture.h"
#include "Uid.h"

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace
{
    // Rutas en UTF-8 <-> std::filesystem::path. Con std::string a secas, Windows interpretaria la
    // ruta en la codificacion ANSI y una carpeta con tildes no se encontraria.
    fs::path FromUtf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
    std::string ToUtf8(const fs::path& p)
    {
        const std::u8string u = p.u8string();
        return std::string(u.begin(), u.end());
    }

    std::string Lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return s;
    }

    // Fecha de modificacion como entero, para compararla con la guardada en el .meta.
    int64_t FileStamp(const fs::path& p)
    {
        std::error_code ec;
        const auto t = fs::last_write_time(p, ec);
        return ec ? 0 : int64_t(t.time_since_epoch().count());
    }

    fs::path MetaPath(const fs::path& asset) { return fs::path(asset).concat(".meta"); }

    json ReadMeta(const fs::path& asset)
    {
        std::ifstream file(MetaPath(asset));
        if (!file) return json::object();
        json meta = json::parse(file, nullptr, false);   // sin excepciones: un .meta roto se ignora
        return meta.is_object() ? meta : json::object();
    }

    bool WriteMeta(const fs::path& asset, const json& meta)
    {
        std::ofstream file(MetaPath(asset), std::ios::trunc);
        file << meta.dump(2) << '\n';
        return bool(file);
    }

    uint64_t MetaUid(const json& meta)
    {
        const auto it = meta.find("uid");
        return (it != meta.end() && it->is_number_unsigned()) ? it->get<uint64_t>() : 0;
    }

    // Opciones de importado de las texturas en el .meta ("import"), con los enums como texto para que
    // el .meta se pueda leer y editar a mano. Lo que falte o no se reconozca toma el valor por defecto.
    constexpr const char* FILTER_NAMES[] = { "linear_mipmaps", "linear", "nearest" };
    constexpr const char* WRAP_NAMES[] = { "repeat", "clamp", "mirrored" };

    template <class E, size_t N>
    E EnumFromJson(const json& j, const char* key, const char* const (&names)[N], E fallback)
    {
        const auto it = j.find(key);
        if (it == j.end() || !it->is_string()) return fallback;
        for (size_t i = 0; i < N; ++i)
            if (it->get<std::string>() == names[i]) return E(i);
        return fallback;
    }

    json TextureOptionsToJson(const TextureImportOptions& o)
    {
        return { { "filter", FILTER_NAMES[size_t(o.sampler.filter)] }, { "wrapS", WRAP_NAMES[size_t(o.sampler.wrapS)] },
            { "wrapT", WRAP_NAMES[size_t(o.sampler.wrapT)] }, { "flipX", o.flipX }, { "flipY", o.flipY } };
    }

    TextureImportOptions TextureOptionsFromMeta(const json& meta)
    {
        TextureImportOptions o;
        const auto it = meta.find("import");
        if (it == meta.end() || !it->is_object()) return o;
        const json& j = *it;
        o.sampler.filter = EnumFromJson(j, "filter", FILTER_NAMES, o.sampler.filter);
        o.sampler.wrapS = EnumFromJson(j, "wrapS", WRAP_NAMES, o.sampler.wrapS);
        o.sampler.wrapT = EnumFromJson(j, "wrapT", WRAP_NAMES, o.sampler.wrapT);
        o.flipX = j.value("flipX", false);
        o.flipY = j.value("flipY", false);
        return o;
    }

    // Lo mismo para los modelos.
    constexpr const char* AXIS_NAMES[] = { "y_up", "z_up", "custom" };

    json ModelOptionsToJson(const ModelImportOptions& o)
    {
        return { { "globalScale", o.globalScale }, { "axis", AXIS_NAMES[size_t(o.axis)] },
            { "customRotation", { o.customRotation.x, o.customRotation.y, o.customRotation.z } },
            { "ignoreCameras", o.ignoreCameras }, { "ignoreLights", o.ignoreLights } };
    }

    ModelImportOptions ModelOptionsFromMeta(const json& meta)
    {
        ModelImportOptions o;
        const auto it = meta.find("import");
        if (it == meta.end() || !it->is_object()) return o;
        const json& j = *it;
        if (const auto s = j.find("globalScale"); s != j.end() && s->is_number())
            o.globalScale = std::max(0.0001f, s->get<float>());   // escala 0 dejaria el modelo sin matriz invertible
        o.axis = EnumFromJson(j, "axis", AXIS_NAMES, o.axis);
        if (const auto r = j.find("customRotation"); r != j.end() && r->is_array() && r->size() == 3 &&
            (*r)[0].is_number() && (*r)[1].is_number() && (*r)[2].is_number())
            o.customRotation = glm::vec3((*r)[0].get<float>(), (*r)[1].get<float>(), (*r)[2].get<float>());
        o.ignoreCameras = j.value("ignoreCameras", true);
        o.ignoreLights = j.value("ignoreLights", true);
        return o;
    }
}

Resource::Type ResourceManager::TypeOfExtension(const std::string& path, bool& supported)
{
    const std::string ext = Lower(FromUtf8(path).extension().string());
    supported = true;
    if (ext == ".fbx") return Resource::Type::Model;
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp" || ext == ".dds")
        return Resource::Type::Texture;
    supported = false;
    return Resource::Type::Mesh;
}

std::string ResourceManager::AssetsDir() const { return ToUtf8(assetsDir); }

std::string ResourceManager::RelativeToAssets(const fs::path& file) const
{
    const fs::path rel = fs::weakly_canonical(file).lexically_relative(fs::weakly_canonical(assetsDir));
    if (rel.empty() || *rel.begin() == "..") return {};
    const std::u8string u = rel.generic_u8string();
    return std::string(u.begin(), u.end());
}

fs::path ResourceManager::LibraryFile(Resource::Type type, uint64_t uid) const
{
    switch (type)
    {
    case Resource::Type::Mesh:    return libraryDir / "Meshes" / (std::to_string(uid) + ".mesh");
    case Resource::Type::Texture: return libraryDir / "Textures" / (std::to_string(uid) + ".tex");
    default:                    return libraryDir / "Models" / (std::to_string(uid) + ".model");
    }
}

Resource* ResourceManager::Register(uint64_t uid, Resource::Type type, const std::string& name, const std::string& assetPath)
{
    // Si ya existia (reimportar) se conserva el mismo objeto: si esta cargado, sus usuarios no notan nada.
    std::unique_ptr<Resource>& slot = resources[uid];
    if (!slot)
    {
        switch (type)
        {
        case Resource::Type::Mesh:    slot = std::make_unique<ResourceMesh>(uid); break;
        case Resource::Type::Texture: slot = std::make_unique<ResourceTexture>(uid); break;
        case Resource::Type::Model:   slot = std::make_unique<ResourceModel>(uid); break;
        }
    }
    slot->name = name;
    slot->assetPath = assetPath;
    slot->libraryPath = ToUtf8(LibraryFile(type, uid));
    return slot.get();
}

ResourceManager::~ResourceManager()
{
    if (instance == this) instance = nullptr;
}

void ResourceManager::Init(const std::string& baseDir)
{
    instance = this;
    assetsDir = FromUtf8(baseDir) / "Assets";
    libraryDir = FromUtf8(baseDir) / "Library";
    std::error_code ec;
    for (const char* sub : { "Meshes", "Textures", "Models" })
        fs::create_directories(libraryDir / sub, ec);
    fs::create_directories(assetsDir, ec);

    // Primitivas: recursos internos con UID fijo. Se generan una vez y luego se cargan de Library.
    struct Builtin { uint64_t uid; const char* name; Mesh (*create)(); };
    const Builtin builtins[] = {
        { UID_CUBE, "Cube", [] { return CreateCubeMesh(); } },
        { UID_SPHERE, "Sphere", [] { return CreateSphereMesh(); } },
        { UID_CYLINDER, "Cylinder", [] { return CreateCylinderMesh(); } },
        { UID_CONE, "Cone", [] { return CreateConeMesh(); } },
        { UID_PLANE, "Plane", [] { return CreatePlaneMesh(); } },
    };
    for (const Builtin& b : builtins)
    {
        const Resource* r = Register(b.uid, Resource::Type::Mesh, std::string(b.name) + " (built-in)", "");
        if (!fs::exists(LibraryFile(Resource::Type::Mesh, b.uid)))
        {
            Mesh mesh = b.create();
            mesh.name = b.name;
            SaveMeshFile(r->libraryPath, mesh);
        }
    }

    ImportAll();
}

std::vector<uint64_t> ResourceManager::ImportAll()
{
    // Lo registrado cuyo asset ya no esta (borrado desde Windows): fuera, como un Delete del editor.
    std::vector<uint64_t> removed;
    {
        std::error_code existsEc;
        std::set<std::string> missing;
        for (const auto& [uid, r] : resources)
            if (!r->assetPath.empty() && !fs::exists(assetsDir / FromUtf8(r->assetPath), existsEc)) missing.insert(r->assetPath);
        for (const std::string& assetPath : missing)
        {
            Console::LogInfo("Assets/%s ya no existe en disco: se quita del registro", assetPath.c_str());
            const std::vector<uint64_t> r = DeleteAsset(assetPath);
            removed.insert(removed.end(), r.begin(), r.end());
        }
    }

    // Todo Assets/: primero las texturas, para que los FBX encuentren las suyas ya importadas.
    std::error_code ec;
    std::vector<fs::path> textures, models;
    for (const auto& item : fs::recursive_directory_iterator(assetsDir, fs::directory_options::skip_permission_denied, ec))
    {
        if (!item.is_regular_file()) continue;
        bool supported = false;
        const Resource::Type type = TypeOfExtension(ToUtf8(item.path()), supported);
        if (!supported) continue;
        (type == Resource::Type::Texture ? textures : models).push_back(item.path());
    }
    for (const fs::path& p : textures) ImportTexture(p);
    for (const fs::path& p : models) ImportModel(p, {});

    Console::LogInfo("Recursos: %zu registrados (%zu texturas y %zu modelos en Assets/)", resources.size(), textures.size(), models.size());
    return removed;
}

uint64_t ResourceManager::ImportAsset(const std::string& absolutePath)
{
    bool supported = false;
    const Resource::Type type = TypeOfExtension(absolutePath, supported);
    if (!supported)
    {
        Console::LogError("Formato no soportado: %s", absolutePath.c_str());
        return 0;
    }
    const fs::path path = FromUtf8(absolutePath);
    return type == Resource::Type::Texture ? ImportTexture(path) : ImportModel(path, {});
}

uint64_t ResourceManager::ImportExternalFile(const std::string& absolutePath, const std::string& targetFolder)
{
    const fs::path source = FromUtf8(absolutePath);
    if (!RelativeToAssets(source).empty())
        return ImportAsset(absolutePath);   // ya esta dentro de Assets/

    bool supported = false;
    const Resource::Type type = TypeOfExtension(absolutePath, supported);
    if (!supported)
    {
        Console::LogError("Formato no soportado: %s", absolutePath.c_str());
        return 0;
    }

    std::error_code ec;
    const fs::path folder = assetsDir / FromUtf8(targetFolder);
    fs::create_directories(folder, ec);
    const fs::path target = folder / source.filename();
    const std::string targetRel = RelativeToAssets(target);
    if (fs::exists(target))
        Console::LogInfo("Ya hay un Assets/%s: se usa ese", targetRel.c_str());
    else if (!fs::copy_file(source, target, ec))
    {
        Console::LogError("No se pudo copiar %s a Assets/%s (%s)", absolutePath.c_str(), targetFolder.c_str(), ec.message().c_str());
        return 0;
    }
    else
        Console::LogInfo("Copiado a Assets/%s", targetRel.c_str());

    return type == Resource::Type::Texture ? ImportTexture(target) : ImportModel(target, source.parent_path());
}

uint64_t ResourceManager::ImportTexture(const fs::path& asset, const TextureImportOptions* forced)
{
    const std::string rel = RelativeToAssets(asset);
    json meta = ReadMeta(asset);
    uint64_t uid = MetaUid(meta);
    if (uid == 0) uid = GenerateUID();

    // Las opciones de importado salen del .meta: con Library borrada, el .tex se rehace igual.
    const TextureImportOptions options = forced ? *forced : TextureOptionsFromMeta(meta);
    const fs::path lib = LibraryFile(Resource::Type::Texture, uid);
    const int64_t stamp = FileStamp(asset);
    const bool upToDate = !forced && MetaUid(meta) != 0 && meta.value("timestamp", int64_t(0)) == stamp &&
        meta.value("format", uint32_t(0)) == TEX_FORMAT_VERSION &&   // un .tex antiguo se rehace
        fs::exists(lib);
    if (!upToDate)
    {
        TextureData data;
        if (!DecodeImageFile(ToUtf8(asset), data, options) || !SaveTextureFile(ToUtf8(lib), data))
        {
            Console::LogError("No se pudo importar la textura %s", rel.c_str());
            return 0;
        }
        meta = { { "uid", uid }, { "type", "texture" }, { "format", TEX_FORMAT_VERSION }, { "timestamp", stamp },
            { "import", TextureOptionsToJson(options) } };
        WriteMeta(asset, meta);
        Console::LogInfo("Importada textura %s -> Library/Textures/%llu.tex", rel.c_str(), (unsigned long long)uid);
    }

    Register(uid, Resource::Type::Texture, rel, rel);
    byAssetPath[rel] = uid;
    return uid;
}

// Convierte el arbol de nodos de Assimp al del .model, con los UIDs de cada malla y de su textura.
static void ConvertNode(const ModelNode& node, const std::vector<uint64_t>& meshUids,
    const std::vector<uint64_t>& textureUids, const std::vector<Mesh>& meshes, ModelNodeData& out)
{
    out.name = node.name;
    out.transform = node.transform;
    out.kind = node.kind;
    out.cameraFovDeg = node.cameraFovDeg;
    // Near y far tal cual: escalarlos con la escala de unidades los dejaba inservibles (Street trae
    // 0.1 y 100, que con su escala serian 1 mm y 1 m) y coinciden con los de la camara por defecto.
    out.cameraNear = std::max(0.001f, node.cameraNear);
    out.cameraFar = std::max(out.cameraNear * 2.0f, node.cameraFar);
    for (unsigned int idx : node.meshIndices)
        out.meshes.push_back({ meshUids[idx], textureUids[idx], meshes[idx].name, meshes[idx].diffuseColor });
    for (const ModelNode& child : node.children)
        ConvertNode(child, meshUids, textureUids, meshes, out.children.emplace_back());
}

static int CountNodes(const ModelNodeData& node)
{
    int n = 1;
    for (const ModelNodeData& child : node.children) n += CountNodes(child);
    return n;
}

uint64_t ResourceManager::ImportModel(const fs::path& asset, const fs::path& extraTextureDir, const ModelImportOptions* forced)
{
    const std::string rel = RelativeToAssets(asset);
    const std::string fileName = ToUtf8(asset.filename());
    json meta = ReadMeta(asset);
    uint64_t modelUid = MetaUid(meta);
    if (modelUid == 0) modelUid = GenerateUID();

    // UIDs de las mallas guardados en el .meta, por orden: reimportar conserva los mismos.
    std::vector<uint64_t> meshUids;
    std::vector<std::string> meshNames;
    if (meta.contains("meshes") && meta["meshes"].is_array())
        for (const json& m : meta["meshes"])
        {
            meshUids.push_back(MetaUid(m));
            meshNames.push_back(m.value("name", std::string()));
        }

    // Las opciones de importado salen del .meta: con Library borrada, el .model se rehace igual.
    const ModelImportOptions options = forced ? *forced : ModelOptionsFromMeta(meta);
    const int64_t stamp = FileStamp(asset);
    bool upToDate = !forced && MetaUid(meta) != 0 && meta.value("timestamp", int64_t(0)) == stamp &&
        meta.value("format", uint32_t(0)) == MODEL_FORMAT_VERSION &&   // un .model antiguo se rehace
        fs::exists(LibraryFile(Resource::Type::Model, modelUid));
    for (uint64_t uid : meshUids)
        upToDate = upToDate && uid != 0 && fs::exists(LibraryFile(Resource::Type::Mesh, uid));

    if (!upToDate)
    {
        Model model = ::LoadModel(ToUtf8(asset), options);
        if (model.meshes.empty())
        {
            Console::LogError("No se pudo importar el modelo %s", rel.c_str());
            return 0;
        }

        meshUids.resize(model.meshes.size(), 0);
        meshNames.assign(model.meshes.size(), {});
        std::vector<uint64_t> textureUids(model.meshes.size(), 0);
        std::map<std::string, uint64_t> texturesByName;   // una textura la pueden usar varias mallas
        const fs::path assetDir = asset.parent_path();

        for (size_t i = 0; i < model.meshes.size(); ++i)
        {
            Mesh& mesh = model.meshes[i];
            if (meshUids[i] == 0) meshUids[i] = GenerateUID();
            meshNames[i] = mesh.name;
            SaveMeshFile(ToUtf8(LibraryFile(Resource::Type::Mesh, meshUids[i])), mesh);

            if (mesh.texturePath.empty()) continue;
            // La ruta del material puede ser solo el nombre de archivo o la ruta absoluta del PC donde
            // se exporto el FBX (que aqui no existe): se busca solo el nombre, junto al .fbx.
            const fs::path texName = FromUtf8(mesh.texturePath).filename();
            auto cached = texturesByName.find(ToUtf8(texName));
            if (cached == texturesByName.end())
            {
                fs::path texAsset = assetDir / texName;
                std::error_code ec;
                // Arrastrado desde fuera: la textura se trae a Assets/ junto al FBX.
                if (!fs::exists(texAsset) && !extraTextureDir.empty() && fs::exists(extraTextureDir / texName) &&
                    fs::copy_file(extraTextureDir / texName, texAsset, ec))
                    Console::LogInfo("Copiado a Assets/: %s", ToUtf8(texName).c_str());

                uint64_t texUid = 0;
                if (fs::exists(texAsset)) texUid = ImportTexture(texAsset);
                if (texUid == 0) Console::LogError("Textura no encontrada junto a %s: %s (se usa la checker)", fileName.c_str(), ToUtf8(texName).c_str());
                cached = texturesByName.emplace(ToUtf8(texName), texUid).first;
            }
            textureUids[i] = cached->second;
        }

        // La raiz del .model lleva el nombre del archivo, la escala (de unidades por la global) y el giro
        // de los ejes, por encima del nodo raiz: mover o escalar esa raiz afecta al modelo entero.
        // (La Baker House necesita +90 en X: sus vertices ya vienen con Y arriba pero su nodo los gira
        // -90. Antes se corregia por nombre; ahora lo dice su .meta, con axis "custom".)
        // Giro en grados aplicado como yaw (Y), pitch (X) y roll (Z), igual que el Transform.
        const glm::vec3 axisRad = glm::radians(options.AxisRotation());
        const glm::mat4 fix = glm::scale(glm::yawPitchRoll(axisRad.y, axisRad.x, axisRad.z),
                                         glm::vec3(model.unitScale * options.globalScale));

        ModelNodeData root;
        ConvertNode(model.root, meshUids, textureUids, model.meshes, root);
        root.name = ToUtf8(asset.stem());
        root.transform = fix * root.transform;
        SaveModelFile(ToUtf8(LibraryFile(Resource::Type::Model, modelUid)), root);

        json metaMeshes = json::array();
        for (size_t i = 0; i < meshUids.size(); ++i)
            metaMeshes.push_back({ { "uid", meshUids[i] }, { "name", meshNames[i] } });
        meta = { { "uid", modelUid }, { "type", "model" }, { "format", MODEL_FORMAT_VERSION }, { "timestamp", stamp },
            { "import", ModelOptionsToJson(options) }, { "meshes", metaMeshes },
            { "info", { { "nodes", CountNodes(root) }, { "cameras", model.cameraCount }, { "lights", model.lightCount } } } };
        WriteMeta(asset, meta);
        Console::LogInfo("Importado modelo %s -> Library/Models/%llu.model (%zu mallas)", rel.c_str(),
            (unsigned long long)modelUid, meshUids.size());
    }

    Register(modelUid, Resource::Type::Model, rel, rel);
    for (size_t i = 0; i < meshUids.size(); ++i)
        Register(meshUids[i], Resource::Type::Mesh, rel + "/" + meshNames[i], rel);
    byAssetPath[rel] = modelUid;
    return modelUid;
}

uint64_t ResourceManager::FindByAssetPath(const std::string& assetPath) const
{
    const auto it = byAssetPath.find(assetPath);
    return it != byAssetPath.end() ? it->second : 0;
}

const Resource* ResourceManager::Find(uint64_t uid) const
{
    const auto it = resources.find(uid);
    return it != resources.end() ? it->second.get() : nullptr;
}

Resource* ResourceManager::RequestResource(uint64_t uid, Resource::Type type)
{
    const auto it = resources.find(uid);
    if (it == resources.end() || it->second->type != type) return nullptr;
    Resource* r = it->second.get();

    // 0 -> 1: se carga desde Library.
    if (r->referenceCount == 0)
    {
        if (!r->LoadInMemory())
        {
            Console::LogError("No se pudo leer %s %s (%s)", Resource::TypeName(type), r->name.c_str(), r->libraryPath.c_str());
            r->UnloadFromMemory();   // por si se quedo a medias
            return nullptr;
        }
        r->loaded = true;
        Console::LogInfo("Recurso cargado desde Library: %s %s", Resource::TypeName(type), r->name.c_str());
    }
    ++r->referenceCount;
    return r;
}

void ResourceManager::ReleaseResource(uint64_t uid)
{
    // Puede ser de un asset ya borrado (sigue vivo hasta que se suelta su ultima referencia).
    auto it = resources.find(uid);
    const bool deleted = it == resources.end();
    if (deleted)
    {
        it = deletedResources.find(uid);
        if (it == deletedResources.end()) return;
    }
    Resource* r = it->second.get();
    if (r->referenceCount == 0) return;

    // 1 -> 0: se descarga.
    if (--r->referenceCount == 0)
    {
        r->UnloadFromMemory();
        r->loaded = false;
        Console::LogInfo("Recurso descargado (0 referencias): %s %s", Resource::TypeName(r->type), r->name.c_str());
        if (deleted) deletedResources.erase(it);
    }
}

void ResourceManager::Shutdown()
{
    int stillLoaded = 0;
    for (auto* list : { &resources, &deletedResources })
        for (const auto& [uid, r] : *list)
        {
            if (!r->loaded) continue;
            ++stillLoaded;
            Console::LogError("Al salir, %s %s sigue con %u referencias", Resource::TypeName(r->type), r->name.c_str(), r->referenceCount);
            r->UnloadFromMemory();
            r->loaded = false;
        }
    deletedResources.clear();
    if (stillLoaded == 0)
        Console::LogInfo("Al salir: todos los recursos tienen 0 referencias y estan descargados");
}

void ResourceManager::ReloadTexture(uint64_t uid)
{
    const auto it = resources.find(uid);
    if (it == resources.end() || !it->second->loaded) return;   // no cargada: al pedirla ya sale del .tex nuevo
    Resource* r = it->second.get();

    // El mismo objeto (los punteros de los materiales siguen valiendo) con su textura de GL nueva.
    r->UnloadFromMemory();
    if (!r->LoadInMemory())
    {
        Console::LogError("No se pudo recargar la textura %s", r->name.c_str());
        return;
    }
    Console::LogInfo("Textura recargada en el sitio: %s (%u referencias)", r->name.c_str(), r->referenceCount);
}

TextureImportOptions ResourceManager::GetTextureImportOptions(const std::string& assetPath) const
{
    return TextureOptionsFromMeta(ReadMeta(assetsDir / FromUtf8(assetPath)));
}

bool ResourceManager::ApplyTextureImportOptions(const std::string& assetPath, const TextureImportOptions& options)
{
    const uint64_t uid = FindByAssetPath(assetPath);
    const Resource* e = uid ? Find(uid) : nullptr;
    if (!e || e->type != Resource::Type::Texture) return false;
    if (ImportTexture(assetsDir / FromUtf8(assetPath), &options) != uid) return false;
    ReloadTexture(uid);
    return true;
}

ModelImportOptions ResourceManager::GetModelImportOptions(const std::string& assetPath) const
{
    return ModelOptionsFromMeta(ReadMeta(assetsDir / FromUtf8(assetPath)));
}

bool ResourceManager::ApplyModelImportOptions(const std::string& assetPath, const ModelImportOptions& options)
{
    const uint64_t uid = FindByAssetPath(assetPath);
    const Resource* e = uid ? Find(uid) : nullptr;
    if (!e || e->type != Resource::Type::Model) return false;
    return ImportModel(assetsDir / FromUtf8(assetPath), {}, &options) == uid;
}

ResourceManager::ModelInfo ResourceManager::GetModelInfo(const std::string& assetPath) const
{
    const json meta = ReadMeta(assetsDir / FromUtf8(assetPath));
    ModelInfo info;
    if (const auto it = meta.find("info"); it != meta.end() && it->is_object())
    {
        info.nodes = it->value("nodes", 0);
        info.cameras = it->value("cameras", 0);
        info.lights = it->value("lights", 0);
    }
    return info;
}

std::vector<uint64_t> ResourceManager::DeleteAsset(const std::string& assetPath)
{
    std::vector<uint64_t> removed;
    if (assetPath.empty()) return removed;   // los internos (primitivas) no se pueden borrar

    // Sus recursos (un FBX tiene el modelo y sus mallas) fuera del registro y de Library. Lo que este
    // cargado sigue vivo mientras alguien lo use: quien llama debe soltarlo (los GameObjects y el undo).
    std::error_code ec;
    for (auto it = resources.begin(); it != resources.end();)
    {
        if (it->second->assetPath != assetPath) { ++it; continue; }
        fs::remove(FromUtf8(it->second->libraryPath), ec);
        removed.push_back(it->first);
        if (it->second->referenceCount > 0) deletedResources[it->first] = std::move(it->second);
        it = resources.erase(it);
    }
    byAssetPath.erase(assetPath);

    const fs::path asset = assetsDir / FromUtf8(assetPath);
    fs::remove(asset, ec);
    fs::remove(MetaPath(asset), ec);
    if (fs::exists(asset))
        Console::LogError("No se pudo borrar Assets/%s", assetPath.c_str());
    else
        Console::LogInfo("Asset borrado: Assets/%s (%zu recursos fuera de Library)", assetPath.c_str(), removed.size());
    return removed;
}

fs::path ResourceManager::PathFromUtf8(const std::string& s) { return FromUtf8(s); }
std::string ResourceManager::PathToUtf8(const fs::path& p) { return ToUtf8(p); }
