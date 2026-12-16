#pragma once
#include <array>
#include <memory>
#include <vector>
#include <glm/glm.hpp>

struct Frustum;
class GameObject;

// Octree de los GameObject con malla, indexados por su AABB de mundo (diapositiva Space Partitioning:
// Create, Clear, Insert, Remove, Intersect). Solo las hojas guardan objetos; uno que cruza el limite
// entre hojas esta en todas las que toca (Intersect quita los repetidos). Guarda punteros: hay que
// reconstruirlo (Scene::RebuildOctree) cuando los objetos se mueven, y sacar (Remove) los que se borran.
//
// Intersect descarta un nodo entero (con todo su subarbol) si su caja no toca el volumen consultado:
// eso es lo que ahorra el octree frente a probar todos los objetos. Devuelve CANDIDATOS: el test fino
// (AABB del objeto contra el frustum, rayo contra triangulos) lo hace quien consulta.
class Octree
{
public:
    struct Node
    {
        glm::vec3 min{ 0.0f };
        glm::vec3 max{ 0.0f };
        std::vector<GameObject*> objects;
        std::array<std::unique_ptr<Node>, 8> children;

        bool IsLeaf() const { return children[0] == nullptr; }
    };

    // Vacia el arbol y lo deja con una sola hoja que cubre [min, max].
    void Create(const glm::vec3& min, const glm::vec3& max);
    // Borra todos los nodos.
    void Clear();
    // Anade el objeto a las hojas que toca su AABB (si esta dentro de los limites del arbol).
    void Insert(GameObject* go);
    // Quita el objeto de todas las hojas que lo guardan.
    void Remove(GameObject* go);

    // Anade a results los objetos de las hojas que tocan el frustum / que atraviesa el rayo (rayDir
    // normalizado), sin repetidos. Devuelve cuantos nodos ha probado (para Configuration).
    int Intersect(std::vector<GameObject*>& results, const Frustum& frustum) const;
    int Intersect(std::vector<GameObject*>& results, const glm::vec3& rayOrig, const glm::vec3& rayDir) const;

    // Para dibujar el wireframe de debug. nullptr si el arbol esta vacio.
    const Node* GetRoot() const { return root.get(); }
    int NodeCount() const { return nodeCount; }

private:
    static constexpr size_t MAX_OBJECTS = 4;   // objetos por hoja antes de subdividirla...
    static constexpr int MAX_DEPTH = 6;        // ...salvo a esta profundidad

    std::unique_ptr<Node> root;
    int nodeCount = 0;

    void Insert(Node& node, GameObject* go, int depth);
    void Subdivide(Node& node);
    static void Remove(Node& node, GameObject* go);
    static int Intersect(const Node& node, std::vector<GameObject*>& results, const Frustum& frustum);
    static int Intersect(const Node& node, std::vector<GameObject*>& results, const glm::vec3& rayOrig, const glm::vec3& rayDir);
    static void RemoveDuplicates(std::vector<GameObject*>& results, size_t firstNew);
};
