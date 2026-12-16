#include "Octree.h"

#include <algorithm>

#include "GameObject.h"
#include "Geometry.h"

static bool BoxesOverlap(const glm::vec3& aMin, const glm::vec3& aMax, const glm::vec3& bMin, const glm::vec3& bMax)
{
    return aMin.x <= bMax.x && aMax.x >= bMin.x &&
        aMin.y <= bMax.y && aMax.y >= bMin.y &&
        aMin.z <= bMax.z && aMax.z >= bMin.z;
}

void Octree::Create(const glm::vec3& min, const glm::vec3& max)
{
    Clear();
    root = std::make_unique<Node>();
    root->min = min;
    root->max = max;
    nodeCount = 1;
}

void Octree::Clear()
{
    root.reset();
    nodeCount = 0;
}

void Octree::Insert(GameObject* go)
{
    if (root && BoxesOverlap(go->worldAabbMin, go->worldAabbMax, root->min, root->max))
        Insert(*root, go, 0);
}

void Octree::Insert(Node& node, GameObject* go, int depth)
{
    if (node.IsLeaf())
    {
        if (node.objects.size() < MAX_OBJECTS || depth >= MAX_DEPTH)
        {
            node.objects.push_back(go);
            return;
        }
        // Hoja llena: se divide y sus objetos bajan a los hijos junto con el nuevo.
        Subdivide(node);
        std::vector<GameObject*> previous = std::move(node.objects);
        node.objects.clear();
        for (GameObject* old : previous) Insert(node, old, depth);
    }

    for (const auto& child : node.children)
        if (BoxesOverlap(go->worldAabbMin, go->worldAabbMax, child->min, child->max))
            Insert(*child, go, depth + 1);
}

void Octree::Subdivide(Node& node)
{
    const glm::vec3 half = (node.max - node.min) * 0.5f;
    for (int i = 0; i < 8; ++i)
    {
        auto child = std::make_unique<Node>();
        const glm::vec3 offset((i & 1) ? half.x : 0.0f, (i & 2) ? half.y : 0.0f, (i & 4) ? half.z : 0.0f);
        child->min = node.min + offset;
        child->max = child->min + half;
        node.children[i] = std::move(child);
    }
    nodeCount += 8;
}

void Octree::Remove(GameObject* go)
{
    if (root) Remove(*root, go);
}

// Se busca en todas las hojas (no por su AABB): si el objeto se ha movido desde que se inserto, su
// AABB actual ya no dice en que hojas esta. Los nodos no se vuelven a juntar; el siguiente
// RebuildOctree deja el arbol ajustado.
void Octree::Remove(Node& node, GameObject* go)
{
    if (node.IsLeaf())
    {
        node.objects.erase(std::remove(node.objects.begin(), node.objects.end(), go), node.objects.end());
        return;
    }
    for (const auto& child : node.children)
        Remove(*child, go);
}

int Octree::Intersect(std::vector<GameObject*>& results, const Frustum& frustum) const
{
    if (!root) return 0;
    const size_t firstNew = results.size();
    const int tests = Intersect(*root, results, frustum);
    RemoveDuplicates(results, firstNew);
    return tests;
}

int Octree::Intersect(std::vector<GameObject*>& results, const glm::vec3& rayOrig, const glm::vec3& rayDir) const
{
    if (!root) return 0;
    const size_t firstNew = results.size();
    const int tests = Intersect(*root, results, rayOrig, rayDir);
    RemoveDuplicates(results, firstNew);
    return tests;
}

// Si la caja del nodo no toca el frustum, se descarta con todo su subarbol. Si lo toca: una hoja anade
// sus objetos y un nodo interior pregunta a sus hijos. Devuelve los nodos probados.
int Octree::Intersect(const Node& node, std::vector<GameObject*>& results, const Frustum& frustum)
{
    if (!AABBInsideFrustum(frustum, node.min, node.max)) return 1;
    if (node.IsLeaf())
    {
        results.insert(results.end(), node.objects.begin(), node.objects.end());
        return 1;
    }
    int tests = 1;
    for (const auto& child : node.children)
        tests += Intersect(*child, results, frustum);
    return tests;
}

// Igual que la del frustum, con el rayo.
int Octree::Intersect(const Node& node, std::vector<GameObject*>& results, const glm::vec3& rayOrig, const glm::vec3& rayDir)
{
    float t = 0.0f;
    if (!RayIntersectsAABB(rayOrig, rayDir, node.min, node.max, t)) return 1;
    if (node.IsLeaf())
    {
        results.insert(results.end(), node.objects.begin(), node.objects.end());
        return 1;
    }
    int tests = 1;
    for (const auto& child : node.children)
        tests += Intersect(*child, results, rayOrig, rayDir);
    return tests;
}

// Un objeto que cruza el limite entre hojas sale una vez por hoja. Se quitan los repetidos de lo
// anadido por esta consulta, sin tocar lo que el llamador ya tuviera en results.
void Octree::RemoveDuplicates(std::vector<GameObject*>& results, size_t firstNew)
{
    std::sort(results.begin() + firstNew, results.end());
    results.erase(std::unique(results.begin() + firstNew, results.end()), results.end());
}
