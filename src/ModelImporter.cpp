#include "ModelImporter.h"

#include <algorithm>
#include <cmath>
#include <assimp/config.h>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/euler_angles.hpp>

#include "BinaryFile.h"
#include "Logger.h"
#include "MeshImporter.h"

namespace
{
    constexpr uint32_t MODEL_MAGIC = FileMagic("AMDL");
}

static glm::mat4 AiToGlm(const aiMatrix4x4& m)
{
    return glm::mat4(
        m.a1, m.b1, m.c1, m.d1,
        m.a2, m.b2, m.c2, m.d2,
        m.a3, m.b3, m.c3, m.d3,
        m.a4, m.b4, m.c4, m.d4
    );
}

// Que camaras y luces del archivo se conservan al copiar los nodos.
struct NodeContext
{
    const aiScene* scene;
    bool keepCameras;
    bool keepLights;
};

// Assimp enlaza camaras y luces con su nodo por el nombre.
static const aiCamera* FindCamera(const aiScene* scene, const aiString& name)
{
    for (unsigned int i = 0; i < scene->mNumCameras; ++i)
        if (scene->mCameras[i]->mName == name) return scene->mCameras[i];
    return nullptr;
}

static bool IsLight(const aiScene* scene, const aiString& name)
{
    for (unsigned int i = 0; i < scene->mNumLights; ++i)
        if (scene->mLights[i]->mName == name) return true;
    return false;
}

// Copia la rama de nodos de Assimp. Los nodos sin ninguna malla en toda su rama (ayudantes del
// exportador, y las camaras y luces si se ignoran) se descartan: no aportan nada a la escena.
// Devuelve false si se descarta.
static bool ProcessNode(const aiNode* aiNode, const NodeContext& ctx, ModelNode& out)
{
    out.name = aiNode->mName.C_Str();
    out.transform = AiToGlm(aiNode->mTransformation);
    out.meshIndices.assign(aiNode->mMeshes, aiNode->mMeshes + aiNode->mNumMeshes);

    const aiCamera* cam = ctx.keepCameras ? FindCamera(ctx.scene, aiNode->mName) : nullptr;
    if (cam)
    {
        out.kind = NodeKind::Camera;
        // La orientacion es la del nodo tal cual: el FBX ya la trae con la convencion del motor (mira
        // hacia -Z del nodo, con Y arriba). Assimp da mLookAt = +X, pero no corresponde: en Street
        // el -Z del nodo apunta justo a "Camera001.Target" y +X le queda perpendicular (comprobado con
        // una sonda), asi que usar mLookAt la dejaba mirando de lado.
        // mHorizontalFOV es la mitad del angulo horizontal, en radianes; el motor usa el vertical entero.
        const float aspect = cam->mAspect > 0.0f ? cam->mAspect : 16.0f / 9.0f;
        out.cameraFovDeg = glm::clamp(glm::degrees(2.0f * std::atan(std::tan(cam->mHorizontalFOV) / aspect)), 1.0f, 179.0f);
        out.cameraNear = cam->mClipPlaneNear;
        out.cameraFar = cam->mClipPlaneFar;
        Console::LogInfo("Assimp: camara '%s' (FOV vertical %.1f, near %.3f, far %.1f)",
            out.name.c_str(), out.cameraFovDeg, out.cameraNear, out.cameraFar);
    }
    else if (ctx.keepLights && IsLight(ctx.scene, aiNode->mName))
    {
        out.kind = NodeKind::Light;   // el motor no tiene luces: queda como un GameObject vacio con su nombre
        Console::LogInfo("Assimp: luz '%s' (se importa como GameObject vacio)", out.name.c_str());
    }

    for (unsigned int i = 0; i < aiNode->mNumChildren; ++i)
    {
        ModelNode child;
        if (ProcessNode(aiNode->mChildren[i], ctx, child))
            out.children.push_back(std::move(child));
    }
    return !out.meshIndices.empty() || !out.children.empty() || out.kind != NodeKind::Node;
}

Model ModelImporter::Import(const std::string& path, const ModelImportOptions& options)
{
    Model model;
    Assimp::Importer importer;

    // Sin esto, Assimp conserva los pivotes de FBX como nodos intermedios ("$AssimpFbx$_Rotation"...),
    // que llenarian la Hierarchy de objetos que el usuario no ha creado. Se funden en el nodo real.
    importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);

    Console::LogInfo("Assimp: importando %s", path.c_str());
    // Sin aiProcess_PreTransformVertices: los nodos (y su transformacion) se conservan, asi cada
    // pieza del modelo es un GameObject que gira y escala alrededor de su propio pivote.
    const aiScene* scene = importer.ReadFile(
        path,
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_CalcTangentSpace |
        aiProcess_JoinIdenticalVertices |
        aiProcess_OptimizeMeshes
    );

    if (!scene) {
        Console::LogError("Assimp error: %s", importer.GetErrorString());
        return model;
    }

    {
        // UnitScaleFactor (FBX): centimetros por unidad nativa del archivo.
        // Si no hay metadata, se asume 1.0 (cm), el caso mas comun.
        // Assimp guarda UnitScaleFactor como float; Get<double> falla en silencio por el tipo y
        // dejaba siempre el valor por defecto (los modelos con otra unidad salian mal escalados).
        float unitScaleFactor = 1.0f;
        if (scene->mMetaData)
        {
            double asDouble = 0.0;
            if (!scene->mMetaData->Get("UnitScaleFactor", unitScaleFactor) &&
                scene->mMetaData->Get("UnitScaleFactor", asDouble))
            {
                unitScaleFactor = static_cast<float>(asDouble);
            }
        }
        model.unitScale = unitScaleFactor / 100.0f;
    }

    if (!scene->HasMeshes()) {
        Console::LogError("Assimp: %s no contiene mallas", path.c_str());
        return model;
    }

    Console::LogInfo("Assimp: %u mallas, %u materiales, %u camaras, %u luces", scene->mNumMeshes, scene->mNumMaterials,
        scene->mNumCameras, scene->mNumLights);
    model.meshes.reserve(scene->mNumMeshes);
    for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
        model.meshes.push_back(MeshImporter::Import(scene->mMeshes[i], scene));
    }
    model.cameraCount = scene->mNumCameras;
    model.lightCount = scene->mNumLights;
    ProcessNode(scene->mRootNode, { scene, !options.ignoreCameras, !options.ignoreLights }, model.root);
    return model;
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

ModelNodeData ModelImporter::CreateNodeTree(const Model& model, const std::vector<uint64_t>& meshUids,
    const std::vector<uint64_t>& textureUids, const std::string& rootName, const ModelImportOptions& options)
{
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
    root.name = rootName;
    root.transform = fix * root.transform;
    return root;
}

static void PutNode(BinaryWriter& w, const ModelNodeData& node)
{
    w.PutString(node.name);
    w.Put(node.transform);
    w.Put(node.kind);
    if (node.kind == NodeKind::Camera)
    {
        w.Put(node.cameraFovDeg);
        w.Put(node.cameraNear);
        w.Put(node.cameraFar);
    }
    w.Put(uint32_t(node.meshes.size()));
    for (const ModelMeshRef& m : node.meshes)
    {
        w.Put(m.meshUid);
        w.Put(m.textureUid);
        w.PutString(m.name);
        w.Put(m.color);
    }
    w.Put(uint32_t(node.children.size()));
    for (const ModelNodeData& child : node.children) PutNode(w, child);
}

static void GetNode(BinaryReader& r, ModelNodeData& node, int depth)
{
    if (depth > 256) { r.ok = false; return; }   // un arbol tan profundo solo puede ser basura
    node.name = r.GetString();
    node.transform = r.Get<glm::mat4>();
    node.kind = r.Get<NodeKind>();
    if (uint32_t(node.kind) > uint32_t(NodeKind::Light)) { r.ok = false; return; }
    if (node.kind == NodeKind::Camera)
    {
        node.cameraFovDeg = r.Get<float>();
        node.cameraNear = r.Get<float>();
        node.cameraFar = r.Get<float>();
    }
    const uint32_t meshCount = r.Get<uint32_t>();
    for (uint32_t i = 0; r.ok && i < meshCount; ++i)
    {
        ModelMeshRef m;
        m.meshUid = r.Get<uint64_t>();
        m.textureUid = r.Get<uint64_t>();
        m.name = r.GetString();
        m.color = glm::clamp(r.Get<glm::vec3>(), 0.0f, 1.0f);
        node.meshes.push_back(std::move(m));
    }
    const uint32_t childCount = r.Get<uint32_t>();
    for (uint32_t i = 0; r.ok && i < childCount; ++i)
        GetNode(r, node.children.emplace_back(), depth + 1);
}

bool ModelImporter::Save(const std::string& utf8Path, const ModelNodeData& root)
{
    BinaryWriter w;
    w.Put(MODEL_MAGIC);
    w.Put(MODEL_FORMAT_VERSION);
    PutNode(w, root);
    return w.SaveTo(utf8Path);
}

bool ModelImporter::Load(const std::string& utf8Path, ModelNodeData& out)
{
    BinaryReader r;
    if (!r.Load(utf8Path) || !r.Header(MODEL_MAGIC, MODEL_FORMAT_VERSION)) return false;
    out = ModelNodeData{};
    GetNode(r, out, 0);
    return r.ok;
}
