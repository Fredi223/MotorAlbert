#pragma once

#include <string>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>

// Malla del motor: vertices e indices en memoria (los rellena MeshImporter) y, tras SetupMesh, en la GPU.
struct Mesh {
    glm::vec3 aabbMin{ 0.0f }; // AABB local, lo calcula SetupMesh
    glm::vec3 aabbMax{ 0.0f };
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint EBO = 0;
    std::string name;          // nombre de la malla en el archivo (vacio en las primitivas)
    std::string texturePath;   // ruta de la textura difusa tal como la guarda el material del FBX
    glm::vec3 diffuseColor{ 1.0f };   // color difuso del material (blanco si tiene textura)
    unsigned int indexCount = 0;
    unsigned int vertexCount = 0;
    std::vector<float> vertices;   // 11 floats por vertice: posicion, normal, uv, color
    std::vector<unsigned int> indices;

    // Normales por cara: un punto por triangulo (centroide + normal, 6 floats) que se dibuja
    // con el mismo shader que las normales por vertice. Los crea SetupMesh.
    GLuint faceNormalVAO = 0;
    GLuint faceNormalVBO = 0;
    unsigned int faceNormalCount = 0;

    void SetupMesh();
    void Draw() const;
    void DrawNormals() const;
    void DrawFaceNormals() const;
    void Destroy();
};
