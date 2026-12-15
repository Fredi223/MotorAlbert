#pragma once

#include <string>

#include "Mesh.h"

struct aiMesh;
struct aiScene;

// Importador de mallas (diapositiva Custom File Format): Assimp -> Mesh -> Library/Meshes/<uid>.mesh.
// Assimp solo aparece en Import (lo llama ModelImporter con cada malla del FBX).
//
//   .mesh: "AMSH", version, nombre, vertices (11 floats cada uno), indices
namespace MeshImporter
{
    // Copia una malla de Assimp a la estructura del motor (vertices, indices, textura y color del material).
    Mesh Import(const aiMesh* mesh, const aiScene* scene);

    bool Save(const std::string& utf8Path, const Mesh& mesh);
    // Solo datos de CPU: falta SetupMesh para subirla a la GPU.
    bool Load(const std::string& utf8Path, Mesh& out);
}
