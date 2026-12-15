#include "MeshImporter.h"

#include <algorithm>
#include <cfloat>
#include <assimp/scene.h>

#include "BinaryFile.h"
#include "Logger.h"

namespace
{
    constexpr uint32_t MESH_MAGIC = FileMagic("AMSH");
    constexpr uint32_t MESH_VERSION = 1;
    constexpr uint32_t VERTEX_FLOATS = 11;   // pos3 normal3 uv2 color3 (ver Mesh::SetupMesh)
}

// Los vertices se guardan en el espacio local de la malla: la transformacion de su nodo la lleva el
// GameObject (ver ModelImporter y Scene::InstantiateModel).
Mesh MeshImporter::Import(const aiMesh* ai_mesh, const aiScene* scene)
{
    Mesh mesh;
    mesh.name = ai_mesh->mName.C_Str();

    // --- Material / textura ---
    const aiMaterial* material = scene->mMaterials[ai_mesh->mMaterialIndex];
    aiString path;
    if (AI_SUCCESS == material->GetTexture(aiTextureType_DIFFUSE, 0, &path))
    {
        mesh.texturePath = path.C_Str();
    }
    else
    {
        // Sin textura, el material solo trae un color (p. ej. el asfalto y el cesped de Street). Con
        // textura se ignora: 3ds Max deja un gris 0.588 por defecto que oscureceria la textura.
        aiColor3D diffuse(1.0f, 1.0f, 1.0f);
        if (AI_SUCCESS == material->Get(AI_MATKEY_COLOR_DIFFUSE, diffuse))
            mesh.diffuseColor = glm::clamp(glm::vec3(diffuse.r, diffuse.g, diffuse.b), 0.0f, 1.0f);
    }

    // --- Vertices ---
    mesh.vertices.reserve(ai_mesh->mNumVertices * 11);

    // Si la malla no trae UV (p. ej. los exports de Unity sin mapeado), se generan por proyeccion
    // de caja: para cada vertice se usa el plano perpendicular al eje dominante de su normal, y
    // la textura se reparte una vez por el lado mayor de la malla. Hace falta el minimo y la
    // extension de la malla, que se calculan antes.
    const bool hasUVs = ai_mesh->mTextureCoords[0] != nullptr;
    glm::vec3 posMin(FLT_MAX), posMax(-FLT_MAX);
    if (!hasUVs)
    {
        for (unsigned int v = 0; v < ai_mesh->mNumVertices; ++v)
        {
            const glm::vec3 p(ai_mesh->mVertices[v].x, ai_mesh->mVertices[v].y, ai_mesh->mVertices[v].z);
            posMin = glm::min(posMin, p);
            posMax = glm::max(posMax, p);
        }
    }
    const glm::vec3 posSize = posMax - posMin;
    const float uvExtent = std::max(std::max(posSize.x, std::max(posSize.y, posSize.z)), 1e-6f);

    for (unsigned int v = 0; v < ai_mesh->mNumVertices; ++v)
    {
        // POSICION
        const glm::vec3 p(ai_mesh->mVertices[v].x, ai_mesh->mVertices[v].y, ai_mesh->mVertices[v].z);

        mesh.vertices.push_back(p.x);
        mesh.vertices.push_back(p.y);
        mesh.vertices.push_back(p.z);

        // NORMAL
        if (ai_mesh->HasNormals())
        {
            mesh.vertices.push_back(ai_mesh->mNormals[v].x);
            mesh.vertices.push_back(ai_mesh->mNormals[v].y);
            mesh.vertices.push_back(ai_mesh->mNormals[v].z);
        }
        else
        {
            mesh.vertices.insert(mesh.vertices.end(), { 0.f, 1.f, 0.f });
        }

        // UV
        if (ai_mesh->mTextureCoords[0])
        {
            mesh.vertices.push_back(ai_mesh->mTextureCoords[0][v].x);
            // La V de FBX ya tiene el origen abajo, como OpenGL, y la imagen se voltea al cargarla
            // (stbi_set_flip_vertically_on_load): no hay que invertirla aqui. Solo haria falta con
            // aiProcess_ConvertToLeftHanded, que no se usa (el motor es de mano derecha).
            mesh.vertices.push_back(ai_mesh->mTextureCoords[0][v].y);
        }
        else
        {
            const glm::vec3 n = ai_mesh->HasNormals()
                ? glm::vec3(ai_mesh->mNormals[v].x, ai_mesh->mNormals[v].y, ai_mesh->mNormals[v].z)
                : glm::vec3(0.f, 1.f, 0.f);
            const glm::vec3 a = glm::abs(n);
            float u, w;
            if (a.x >= a.y && a.x >= a.z) { u = (p.z - posMin.z) / uvExtent; w = (p.y - posMin.y) / uvExtent; }
            else if (a.y >= a.z)          { u = (p.x - posMin.x) / uvExtent; w = (p.z - posMin.z) / uvExtent; }
            else                          { u = (p.x - posMin.x) / uvExtent; w = (p.y - posMin.y) / uvExtent; }
            mesh.vertices.insert(mesh.vertices.end(), { u, w });
        }

        // COLOR
        mesh.vertices.insert(mesh.vertices.end(), { 1.f, 1.f, 1.f });
    }

    // --- Indices ---
    for (unsigned int f = 0; f < ai_mesh->mNumFaces; ++f)
    {
        const aiFace& face = ai_mesh->mFaces[f];
        for (unsigned int i = 0; i < face.mNumIndices; ++i)
            mesh.indices.push_back(face.mIndices[i]);
    }

    Console::LogInfo("Assimp: malla '%s' -> %zu vertices, %zu indices, textura difusa: %s",
        ai_mesh->mName.C_Str(), mesh.vertices.size() / 11, mesh.indices.size(),
        mesh.texturePath.empty() ? "ninguna" : mesh.texturePath.c_str());
    return mesh;
}

bool MeshImporter::Save(const std::string& utf8Path, const Mesh& mesh)
{
    BinaryWriter w;
    w.Put(MESH_MAGIC);
    w.Put(MESH_VERSION);
    w.PutString(mesh.name);
    w.PutArray(mesh.vertices);
    w.PutArray(mesh.indices);
    return w.SaveTo(utf8Path);
}

bool MeshImporter::Load(const std::string& utf8Path, Mesh& out)
{
    BinaryReader r;
    if (!r.Load(utf8Path) || !r.Header(MESH_MAGIC, MESH_VERSION)) return false;
    out.name = r.GetString();
    r.GetArray(out.vertices);
    r.GetArray(out.indices);
    if (!r.ok || out.vertices.size() % VERTEX_FLOATS != 0) return false;

    // Un indice fuera de rango haria leer a la GPU (y al picking) fuera del buffer de vertices.
    const size_t vertexCount = out.vertices.size() / VERTEX_FLOATS;
    for (unsigned int idx : out.indices)
        if (idx >= vertexCount) return false;
    return true;
}
