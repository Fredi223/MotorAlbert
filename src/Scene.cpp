#include "Scene.h"

#include <algorithm>
#include <cfloat>
#include <chrono>

#include "Geometry.h"
#include "Logger.h"
#include "ResourceManager.h"
#include "ResourceModel.h"

Scene::Scene()
{
    root.name = "Scene";   // uid 0: los hijos de primer nivel tienen como padre "0"
}

// Busca el unique_ptr que posee a go dentro de los hijos de su padre.
static std::vector<std::unique_ptr<GameObject>>::iterator FindInParent(GameObject* go)
{
    auto& siblings = go->parent->children;
    return std::find_if(siblings.begin(), siblings.end(),
        [go](const std::unique_ptr<GameObject>& c) { return c.get() == go; });
}

GameObject* Scene::FindByUid(uint64_t uid)
{
    if (uid == 0) return nullptr;
    std::vector<GameObject*> objects;
    GetAllObjects(objects);
    for (GameObject* go : objects)
        if (go->uid == uid) return go;
    return nullptr;
}

const GameObject* Scene::FindCullingCamera() const
{
    std::vector<GameObject*> objects;
    GetAllObjects(objects);
    for (const GameObject* go : objects)
    {
        const auto* cam = static_cast<const ComponentCamera*>(go->GetComponent(Component::Type::Camera));
        if (cam && cam->active && cam->cullingCamera && go->IsActiveInHierarchy()) return go;
    }
    return nullptr;
}

GameObject* Scene::CreateCamera(const glm::mat4& worldTransform)
{
    GameObject* go = CreateEmpty("Camera");
    go->transform->SetFromMatrix(worldTransform);
    go->CreateComponent(Component::Type::Camera);
    go->UpdateWorld(glm::mat4(1.0f));
    return go;
}

static void UpdateWorldRecursive(GameObject& go, const glm::mat4& parentWorld)
{
    go.UpdateWorld(parentWorld);
    for (auto& child : go.children)
        UpdateWorldRecursive(*child, go.worldMatrix);
}

void Scene::UpdateTransforms()
{
    // La raiz siempre es la identidad, asi que su worldMatrix es la de partida de los hijos.
    for (auto& child : root.children)
        UpdateWorldRecursive(*child, glm::mat4(1.0f));
}

void Scene::RebuildOctree()
{
    UpdateTransforms();

    std::vector<GameObject*> meshObjects;
    GetMeshObjects(meshObjects);

    glm::vec3 minB(FLT_MAX), maxB(-FLT_MAX);
    for (const GameObject* go : meshObjects)
    {
        minB = glm::min(minB, go->worldAabbMin);
        maxB = glm::max(maxB, go->worldAabbMax);
    }

    if (meshObjects.empty())
    {
        // Sin mallas no hay limites reales (degenerarian a +-infinito): da igual cuales, una caja unidad.
        minB = glm::vec3(-1.0f);
        maxB = glm::vec3(1.0f);
    }
    else
    {
        // 10% de holgura para que un objeto en el borde no quede justo en el limite.
        const glm::vec3 margin = (maxB - minB) * 0.1f;
        minB -= margin;
        maxB += margin;
    }

    octree.Create(minB, maxB);
    for (GameObject* go : meshObjects)
        octree.Insert(go);
    // Sin log: se reconstruye en cada frame en que algo se mueve (arrastrar en el Inspector).
}

GameObject* Scene::AddChild(GameObject* parent, std::unique_ptr<GameObject> child)
{
    if (!parent) parent = &root;
    child->parent = parent;
    GameObject* raw = child.get();
    parent->children.push_back(std::move(child));
    raw->UpdateWorld(parent->ComputeWorldMatrix());
    structureDirty = true;
    return raw;
}

// Pone en go la malla y la textura de una referencia del modelo, pidiendolas al gestor (que carga
// cada una una sola vez aunque la usen varios nodos).
static void SetMeshOn(GameObject& go, const ModelMeshRef& ref)
{
    static_cast<ComponentMesh*>(go.CreateComponent(Component::Type::Mesh))->SetMesh(ref.meshUid);
    auto* material = static_cast<ComponentMaterial*>(go.CreateComponent(Component::Type::Material));
    material->SetTexture(ref.textureUid);
    material->color = ref.color;
}

// Un nodo con una sola malla la lleva el mismo; con varias, cada una va en un hijo (un GameObject
// tiene una malla).
static void BuildNode(Scene& scene, const ModelNodeData& node, GameObject& go)
{
    go.transform->SetFromMatrix(node.transform);
    if (node.kind == NodeKind::Camera)
    {
        // Camara del FBX (Import Settings sin "Ignore cameras"): una camara de juego con sus datos.
        auto* cam = static_cast<ComponentCamera*>(go.CreateComponent(Component::Type::Camera));
        cam->fovDeg = node.cameraFovDeg;
        cam->nearPlane = node.cameraNear;
        cam->farPlane = node.cameraFar;
    }
    if (node.meshes.size() == 1)
        SetMeshOn(go, node.meshes[0]);
    else
        for (const ModelMeshRef& ref : node.meshes)
            SetMeshOn(*scene.CreateEmpty(ref.name.empty() ? node.name + "_mesh" : ref.name, &go), ref);

    for (const ModelNodeData& child : node.children)
        BuildNode(scene, child, *scene.CreateEmpty(child.name, &go));
}

GameObject* Scene::InstantiateModel(uint64_t modelUid, ResourceManager& resources)
{
    // Tiempo de cargar el modelo del formato propio (el .model y las mallas y texturas que no estuvieran ya
    // cargadas), para compararlo con el de importar el FBX que sale en la Consola.
    const auto start = std::chrono::steady_clock::now();
    // El modelo (su arbol de nodos) solo hace falta mientras se crean los GameObjects: se pide y se suelta.
    auto* model = static_cast<ResourceModel*>(resources.RequestResource(modelUid, Resource::Type::Model));
    if (!model) return nullptr;

    GameObject* modelRoot = CreateEmpty(model->root.name);
    BuildNode(*this, model->root, *modelRoot);
    Console::LogInfo("Modelo %s cargado desde Library e instanciado en %.1f ms", model->root.name.c_str(),
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    resources.ReleaseResource(modelUid);
    RebuildOctree();
    return modelRoot;
}

GameObject* Scene::CreateEmpty(const std::string& name, GameObject* parent)
{
    auto go = std::make_unique<GameObject>();
    go->uid = GenerateUID();
    go->name = name;
    return AddChild(parent, std::move(go));
}

GameObject* Scene::AddPrimitive(const char* name, uint64_t meshUid)
{
    auto go = std::make_unique<GameObject>();
    go->uid = GenerateUID();
    go->name = name;
    auto* mesh = static_cast<ComponentMesh*>(go->CreateComponent(Component::Type::Mesh));
    mesh->SetMesh(meshUid);
    if (!mesh->GetMesh()) return nullptr;
    go->CreateComponent(Component::Type::Material);   // sin textura: la checker

    GameObject* raw = AddChild(nullptr, std::move(go));
    RebuildOctree();
    Console::LogInfo("Geometria basica creada: %s", name);
    return raw;
}

// Copia profunda de una rama: datos copiados (mallas y texturas compartidas), UIDs nuevos.
static std::unique_ptr<GameObject> CloneTree(const GameObject& src, GameObject* parent)
{
    auto copy = std::make_unique<GameObject>();
    copy->CopyDataFrom(src);
    copy->uid = GenerateUID();
    copy->parent = parent;
    copy->worldMatrix = src.worldMatrix;
    copy->worldAabbMin = src.worldAabbMin;
    copy->worldAabbMax = src.worldAabbMax;
    for (const auto& child : src.children)
        copy->children.push_back(CloneTree(*child, copy.get()));
    return copy;
}

GameObject* Scene::Duplicate(GameObject* go)
{
    if (!go || go == &root) return nullptr;

    auto copy = CloneTree(*go, go->parent);
    copy->name += "_copy";
    copy->transform->position += glm::vec3(0.1f, 0.0f, 0.1f);

    GameObject* raw = copy.get();
    auto& siblings = go->parent->children;
    siblings.insert(FindInParent(go) + 1, std::move(copy));
    structureDirty = true;
    return raw;
}

void Scene::Erase(GameObject* go)
{
    if (!go || go == &root) return;

    // Primero se saca la rama del octree: si no, guardaria punteros a objetos destruidos hasta el
    // siguiente RebuildOctree.
    RemoveFromOctree(*go);

    // Destruye la rama entera. Sus mallas y texturas se descargan solas si nadie mas las usa.
    go->parent->children.erase(FindInParent(go));
    structureDirty = true;
}

bool Scene::Reparent(GameObject* go, GameObject* newParent)
{
    if (!newParent) newParent = &root;
    if (!go || go == &root || go->parent == newParent || newParent == go || newParent->IsDescendantOf(go))
        return false;

    // Conservar la posicion en el mundo: local nuevo = inversa(mundo del padre nuevo) * mundo actual.
    const glm::mat4 world = go->ComputeWorldMatrix();
    go->transform->SetFromMatrix(glm::inverse(newParent->ComputeWorldMatrix()) * world);

    auto it = FindInParent(go);
    std::unique_ptr<GameObject> owned = std::move(*it);
    go->parent->children.erase(it);
    owned->parent = newParent;
    newParent->children.push_back(std::move(owned));

    structureDirty = true;
    return true;
}

void Scene::Clear()
{
    octree.Clear();
    root.children.clear();
    structureDirty = true;
}

void Scene::RemoveFromOctree(GameObject& go)
{
    octree.Remove(&go);
    for (const auto& child : go.children)
        RemoveFromOctree(*child);
}

// Intercambia go con el hermano de al lado (offset -1 = el de antes, +1 = el de despues).
static bool SwapWithSibling(GameObject* go, int offset)
{
    auto& siblings = go->parent->children;
    const std::ptrdiff_t index = FindInParent(go) - siblings.begin();
    const std::ptrdiff_t other = index + offset;
    if (other < 0 || other >= (std::ptrdiff_t)siblings.size()) return false;
    std::swap(siblings[index], siblings[other]);
    return true;
}

bool Scene::MoveUp(GameObject* go)
{
    return go && go != &root && SwapWithSibling(go, -1);
}

bool Scene::MoveDown(GameObject* go)
{
    return go && go != &root && SwapWithSibling(go, +1);
}

void Scene::GetAllObjects(std::vector<GameObject*>& out) const
{
    CollectObjects(root, out, false);
}

void Scene::GetMeshObjects(std::vector<GameObject*>& out) const
{
    CollectObjects(root, out, true);
}

// Los hijos son unique_ptr: get() da GameObject* aunque la escena sea const (la escena no cambia,
// solo se apuntan sus objetos).
void Scene::CollectObjects(const GameObject& node, std::vector<GameObject*>& out, bool onlyWithMesh)
{
    for (const auto& child : node.children)
    {
        if (!onlyWithMesh || child->HasMesh()) out.push_back(child.get());
        CollectObjects(*child, out, onlyWithMesh);
    }
}

