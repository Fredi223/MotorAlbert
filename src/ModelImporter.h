#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>

#include "Mesh.h"

// Importador de modelos (diapositiva Custom File Format): FBX -> Model -> Library/Models/<uid>.model.
// Assimp solo aparece en ModelImporter.cpp y MeshImporter.cpp. Import lee el archivo y llama a
// MeshImporter::Import con cada malla; el ResourceManager guarda las mallas (MeshImporter::Save), importa
// sus texturas (TextureImporter) y guarda el arbol de nodos con los UIDs de todo (Save).
//
//   .model: "AMDL", version, arbol de nodos (nombre, transform, tipo [+ camara], mallas, hijos)

// Version de los .model. La 2 anade el color del material a cada malla y la 3 el tipo de nodo (camara
// o luz, con los datos de la camara). El .meta del modelo la guarda ("format") para reimportar los
// .model de una version anterior.
constexpr uint32_t MODEL_FORMAT_VERSION = 3;

// Opciones de importado de un modelo (FBX), guardadas en su .meta ("import"). La escala y los ejes se
// aplican en la raiz del .model (no en las mallas): reimportar con otros valores no cambia los .mesh.
struct ModelImportOptions
{
    enum class Axis : uint32_t { YUp = 0, ZUp = 1, Custom = 2 };

    float globalScale = 1.0f;              // multiplica la escala de unidades del archivo
    Axis axis = Axis::YUp;                 // Y arriba no gira; Z arriba gira -90 en X
    glm::vec3 customRotation{ 0.0f };      // grados, si axis == Custom
    bool ignoreCameras = true;
    bool ignoreLights = true;

    // Rotacion (grados X, Y, Z, como los del Inspector) que se aplica en la raiz.
    glm::vec3 AxisRotation() const
    {
        if (axis == Axis::ZUp) return glm::vec3(-90.0f, 0.0f, 0.0f);
        return axis == Axis::Custom ? customRotation : glm::vec3(0.0f);
    }
    bool operator==(const ModelImportOptions&) const = default;
};

// Que es un nodo del modelo, aparte de sus mallas: las camaras y las luces solo se conservan si las
// opciones no las ignoran (sin malla, un nodo se descartaria).
enum class NodeKind : uint32_t { Node = 0, Camera = 1, Light = 2 };

// Nodo de la jerarquia de un modelo: transformacion local (relativa al padre) y las mallas que lleva
// (indices en Model::meshes).
struct ModelNode {
    std::string name;
    glm::mat4 transform{ 1.0f };
    std::vector<unsigned int> meshIndices;
    std::vector<ModelNode> children;
    NodeKind kind = NodeKind::Node;
    // Si kind == Camera (FOV vertical en grados; near y far tal como los da Assimp).
    float cameraFovDeg = 60.0f, cameraNear = 0.1f, cameraFar = 100.0f;
};

// Lo que lee Import del FBX.
struct Model {
    std::vector<Mesh> meshes;   // solo datos de CPU, en el espacio local de su nodo
    ModelNode root;
    // Factor de conversion a metros deducido del UnitScaleFactor de los metadatos de Assimp
    // (0.01 si el FBX no lo trae, asumiendo centimetros).
    float unitScale = 0.01f;
    unsigned int cameraCount = 0, lightCount = 0;   // las que trae el archivo (se importen o no)
};

// Una malla dentro de un nodo del modelo: el recurso de malla, el de su textura (0 = sin textura)
// y el color del material.
struct ModelMeshRef
{
    uint64_t meshUid = 0;
    uint64_t textureUid = 0;
    std::string name;
    glm::vec3 color{ 1.0f };
};

// Nodo de un modelo importado: transformacion local (relativa al padre) y las mallas que lleva.
struct ModelNodeData
{
    std::string name;
    glm::mat4 transform{ 1.0f };
    std::vector<ModelMeshRef> meshes;
    std::vector<ModelNodeData> children;
    NodeKind kind = NodeKind::Node;
    float cameraFovDeg = 60.0f, cameraNear = 0.1f, cameraFar = 100.0f;   // si kind == Camera
};

namespace ModelImporter
{
    // Lee un modelo con Assimp conservando su jerarquia de nodos. Sin mallas si falla. De las opciones solo
    // usa ignoreCameras e ignoreLights (la escala y los ejes se ponen en la raiz, en CreateNodeTree).
    Model Import(const std::string& utf8Path, const ModelImportOptions& options = {});

    // Arbol de nodos del .model a partir del importado, con el UID de cada malla y de su textura (por
    // indice de malla). La raiz se llama rootName y lleva la escala y el giro de ejes de las opciones.
    ModelNodeData CreateNodeTree(const Model& model, const std::vector<uint64_t>& meshUids,
        const std::vector<uint64_t>& textureUids, const std::string& rootName, const ModelImportOptions& options);

    bool Save(const std::string& utf8Path, const ModelNodeData& root);
    bool Load(const std::string& utf8Path, ModelNodeData& out);
}
