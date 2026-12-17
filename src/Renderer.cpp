#include "Renderer.h"

#include <vector>
#include <glm/gtc/type_ptr.hpp>

#include "Geometry.h"
#include "Logger.h"
#include "Scene.h"
#include "Shaders.h"

void Renderer::Init(int width, int height)
{
    shaderProgram = CreateShaderProgram(vertexShaderSource, fragmentShaderSource);
    normalShaderProgram = CreateShaderProgram(normalVertexShaderSrc, normalFragmentShaderSrc, normalGeometryShaderSrc);
    gridShaderProgram = CreateShaderProgram(gridVertexShaderSrc, gridFragmentShaderSrc);
    lineShaderProgram = CreateShaderProgram(lineVertexShaderSrc, lineFragmentShaderSrc);

    glUseProgram(shaderProgram);
    glUniform1i(glGetUniformLocation(shaderProgram, "uTexture"), 0);

    uModelLoc = glGetUniformLocation(shaderProgram, "uModel");
    uViewLoc = glGetUniformLocation(shaderProgram, "uView");
    uProjLoc = glGetUniformLocation(shaderProgram, "uProjection");
    uColorLoc = glGetUniformLocation(shaderProgram, "uColor");
    uUseTextureLoc = glGetUniformLocation(shaderProgram, "uUseTexture");
    uUnlitLoc = glGetUniformLocation(shaderProgram, "uUnlit");

    normalUModelLoc = glGetUniformLocation(normalShaderProgram, "uModel");
    normalUViewLoc = glGetUniformLocation(normalShaderProgram, "uView");
    normalUProjLoc = glGetUniformLocation(normalShaderProgram, "uProjection");
    normalULengthLoc = glGetUniformLocation(normalShaderProgram, "uNormalLength");
    normalUColorLoc = glGetUniformLocation(normalShaderProgram, "uNormalColor");

    gridUViewLoc = glGetUniformLocation(gridShaderProgram, "uView");
    gridUProjLoc = glGetUniformLocation(gridShaderProgram, "uProjection");
    lineUViewProjLoc = glGetUniformLocation(lineShaderProgram, "uViewProj");

    // Lineas de debug: posicion (0) + color (1). El VBO se rellena en cada frame (FlushLines).
    glGenVertexArrays(1, &lineVAO);
    glGenBuffers(1, &lineVBO);
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    viewportWidth = width;
    viewportHeight = height;
    CreateViewportFramebuffer();
    CreateCheckerTexture();
    CreateGrid();
}

void Renderer::Shutdown()
{
    glDeleteProgram(shaderProgram);
    glDeleteProgram(normalShaderProgram);
    glDeleteProgram(gridShaderProgram);
    glDeleteProgram(lineShaderProgram);
    glDeleteVertexArrays(1, &lineVAO);
    glDeleteBuffers(1, &lineVBO);
    glDeleteVertexArrays(1, &gridVAO);
    glDeleteBuffers(1, &gridVBO);
    glDeleteTextures(1, &checkerTexture);
    glDeleteFramebuffers(1, &viewportFBO);
    glDeleteTextures(1, &viewportTexture);
    glDeleteRenderbuffers(1, &viewportRBO);
}

// ============================================================
// FRAMEBUFFER PARA EL VIEWPORT DEL EDITOR
// ============================================================
void Renderer::CreateViewportFramebuffer()
{
    glGenFramebuffers(1, &viewportFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, viewportFBO);
    glViewport(0, 0, viewportWidth, viewportHeight);

    glGenTextures(1, &viewportTexture);
    glBindTexture(GL_TEXTURE_2D, viewportTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, viewportWidth, viewportHeight, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, viewportTexture, 0);

    glGenRenderbuffers(1, &viewportRBO);
    glBindRenderbuffer(GL_RENDERBUFFER, viewportRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, viewportWidth, viewportHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, viewportRBO);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Console::LogError("El framebuffer del viewport no esta completo");

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::ResizeViewport(int width, int height)
{
    viewportWidth = width;
    viewportHeight = height;

    glBindTexture(GL_TEXTURE_2D, viewportTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, viewportWidth, viewportHeight, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);

    // El attachment se hace con el FBO del viewport enlazado: sobre el framebuffer por defecto (0)
    // glFramebufferRenderbuffer es un error de OpenGL.
    glBindFramebuffer(GL_FRAMEBUFFER, viewportFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, viewportRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, viewportWidth, viewportHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, viewportRBO);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ============================================================
// CREAR TEXTURA CHECKERBOARD
// ============================================================
void Renderer::CreateCheckerTexture()
{
    const int CHECKERS_WIDTH = 64;
    const int CHECKERS_HEIGHT = 64;
    GLubyte checkerImage[CHECKERS_HEIGHT][CHECKERS_WIDTH][4];

    for (int i = 0; i < CHECKERS_HEIGHT; ++i)
    {
        for (int j = 0; j < CHECKERS_WIDTH; ++j)
        {
            int c = (((((i & 0x8) == 0) ^ ((j & 0x8) == 0)) ? 1 : 0)) * 255;
            checkerImage[i][j][0] = (GLubyte)c; // R
            checkerImage[i][j][1] = (GLubyte)c; // G
            checkerImage[i][j][2] = (GLubyte)c; // B
            checkerImage[i][j][3] = 255;        // A
        }
    }

    glGenTextures(1, &checkerTexture);
    glBindTexture(GL_TEXTURE_2D, checkerTexture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, CHECKERS_WIDTH, CHECKERS_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, checkerImage);

    glBindTexture(GL_TEXTURE_2D, 0);
}

// ========================================================
// CREAR GRID (REJILLA DE REFERENCIA)
// ========================================================
void Renderer::CreateGrid()
{
    std::vector<float> gridVertices;

    int gridSize = 20;
    float spacing = 1.0f;

    for (int i = -gridSize; i <= gridSize; ++i)
    {
        // Líneas paralelas al eje Z (x = i)
        gridVertices.push_back((float)i * spacing);
        gridVertices.push_back(0.0f);
        gridVertices.push_back((float)-gridSize * spacing);

        gridVertices.push_back((float)i * spacing);
        gridVertices.push_back(0.0f);
        gridVertices.push_back((float)gridSize * spacing);

        // Líneas paralelas al eje X (z = i)
        gridVertices.push_back((float)-gridSize * spacing);
        gridVertices.push_back(0.0f);
        gridVertices.push_back((float)i * spacing);

        gridVertices.push_back((float)gridSize * spacing);
        gridVertices.push_back(0.0f);
        gridVertices.push_back((float)i * spacing);
    }
    gridVertexCount = (GLsizei)(gridVertices.size() / 3);

    glGenVertexArrays(1, &gridVAO);
    glGenBuffers(1, &gridVBO);
    glBindVertexArray(gridVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gridVBO);
    glBufferData(GL_ARRAY_BUFFER, gridVertices.size() * sizeof(float), gridVertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

// ========================================================
// LINEAS DE DEBUG
// ========================================================
void Renderer::AddLine(const glm::vec3& a, const glm::vec3& b, const glm::vec3& color)
{
    lineVertices.insert(lineVertices.end(), { a.x, a.y, a.z, color.r, color.g, color.b,
                                              b.x, b.y, b.z, color.r, color.g, color.b });
}

void Renderer::AddBox(const glm::vec3& mn, const glm::vec3& mx, const glm::vec3& color)
{
    // Las 12 aristas: cada esquina i se une con las que difieren en un solo eje (bit).
    auto corner = [&](int i) {
        return glm::vec3((i & 1) ? mx.x : mn.x, (i & 2) ? mx.y : mn.y, (i & 4) ? mx.z : mn.z);
    };
    for (int i = 0; i < 8; ++i)
        for (int bit = 1; bit < 8; bit <<= 1)
            if (!(i & bit)) AddLine(corner(i), corner(i | bit), color);
}

void Renderer::AddFrustum(const glm::mat4& vp, const glm::vec3& color)
{
    glm::vec3 c[8];
    FrustumCorners(vp, c);   // 0-3 plano cercano, 4-7 lejano
    for (int i = 0; i < 4; ++i)
    {
        AddLine(c[i], c[(i + 1) % 4], color);           // cercano
        AddLine(c[4 + i], c[4 + (i + 1) % 4], color);   // lejano
        AddLine(c[i], c[4 + i], color);                 // aristas laterales
    }
}

// Hojas con objetos en azul claro; el resto de nodos, apagados.
void Renderer::AddOctreeBoxes(const Octree::Node& node)
{
    const bool occupiedLeaf = node.IsLeaf() && !node.objects.empty();
    AddBox(node.min, node.max, occupiedLeaf ? glm::vec3(0.3f, 0.6f, 1.0f) : glm::vec3(0.25f, 0.3f, 0.45f));
    if (!node.IsLeaf())
        for (const auto& child : node.children)
            AddOctreeBoxes(*child);
}

void Renderer::FlushLines(const glm::mat4& viewProj)
{
    if (lineVertices.empty()) return;
    glUseProgram(lineShaderProgram);
    glUniformMatrix4fv(lineUViewProjLoc, 1, GL_FALSE, glm::value_ptr(viewProj));
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glBufferData(GL_ARRAY_BUFFER, lineVertices.size() * sizeof(float), lineVertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_LINES, 0, (GLsizei)(lineVertices.size() / 6));
    glBindVertexArray(0);
    lineVertices.clear();
}

void Renderer::DrawSelectionWireframe(const GameObject& go)
{
    if (!go.active) return;   // un hijo desactivado no se dibuja, asi que tampoco se resalta
    go.Draw(uModelLoc);      // no hace nada si no tiene malla (p. ej. el padre vacio de un FBX)
    for (const auto& child : go.children)
        DrawSelectionWireframe(*child);
}

RenderStats Renderer::Render(const Scene& scene, const glm::mat4& view, const glm::mat4& projection,
                             const GameObject* selected)
{
    glBindFramebuffer(GL_FRAMEBUFFER, viewportFBO);
    glViewport(0, 0, viewportWidth, viewportHeight);
    glClearColor(clearColor.r, clearColor.g, clearColor.b, clearColor.a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // === DIBUJAR GRID ===
    glUseProgram(gridShaderProgram);
    glUniformMatrix4fv(gridUViewLoc, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(gridUProjLoc, 1, GL_FALSE, glm::value_ptr(projection));
    glBindVertexArray(gridVAO);
    glDrawArrays(GL_LINES, 0, gridVertexCount);
    glBindVertexArray(0);

    // === FRUSTUM DEL CULLING ===
    // El de la culling camera si la escena tiene una; si no, el de la camara desde la que se mira.
    // Las camaras de juego usan el aspecto del viewport (no hay otra ventana de juego).
    const float aspect = (float)viewportWidth / (float)viewportHeight;
    RenderStats stats;
    glm::mat4 cullViewProj = projection * view;
    if (const GameObject* cullCam = scene.FindCullingCamera())
    {
        cullViewProj = static_cast<const ComponentCamera*>(cullCam->GetComponent(Component::Type::Camera))->GetProjection(aspect) * CameraViewFromWorld(cullCam->worldMatrix);
        stats.cullingCamera = cullCam->name;
    }
    const Frustum frustum = ExtractFrustum(cullViewProj);

    // Con octree, se descartan de golpe los nodos fuera del frustum y solo los objetos que quedan pasan
    // al test fino de su propio AABB. Sin octree (o sin culling) se toman todos los objetos con malla.
    std::vector<GameObject*> candidates;
    if (frustumCulling && scene.useOctree)
        stats.nodeTests = scene.octree.Intersect(candidates, frustum);
    else
        scene.GetMeshObjects(candidates);
    stats.nodesTotal = scene.octree.NodeCount();
    stats.candidates = (int)candidates.size();
    if (frustumCulling) stats.objectTests = stats.candidates;

    // === DIBUJAR MODELOS ===
    glUseProgram(shaderProgram);
    glUniformMatrix4fv(uViewLoc, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(uProjLoc, 1, GL_FALSE, glm::value_ptr(projection));

    for (GameObject* goPtr : candidates)
    {
        const GameObject& go = *goPtr;
        const ComponentMesh* meshComp = go.ActiveMesh();   // el componente se puede haber desactivado este frame
        if (!meshComp || !go.IsActiveInHierarchy()) continue;

        if (frustumCulling && !AABBInsideFrustum(frustum, go.worldAabbMin, go.worldAabbMax))
            continue;

        // Con textura: textura x color. Sin textura: el color liso, o la checker si el color es blanco.
        const GLuint texture = go.ActiveTexture();
        const glm::vec3 color = go.ActiveColor();
        const bool flatColor = texture == 0 && color != glm::vec3(1.0f);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture != 0 ? texture : checkerTexture);
        glUniform3fv(uColorLoc, 1, glm::value_ptr(color));
        glUniform1i(uUseTextureLoc, flatColor ? 0 : 1);

        go.Draw(uModelLoc);
        stats.drawn++;
        if (showAABBs) AddBox(go.worldAabbMin, go.worldAabbMax, glm::vec3(0.2f, 1.0f, 0.2f));

        bool drawNormalsForThis = (meshComp->normalsMode == ComponentMesh::NM_ForceOn) ||
            (meshComp->normalsMode == ComponentMesh::NM_UseGlobal && showNormals);
        const bool drawFaceNormalsForThis = meshComp->showFaceNormals || showFaceNormals;
        if (drawNormalsForThis || drawFaceNormalsForThis)
        {
            glUseProgram(normalShaderProgram);
            const glm::mat4& model = go.worldMatrix;
            glUniformMatrix4fv(normalUModelLoc, 1, GL_FALSE, glm::value_ptr(model));
            glUniformMatrix4fv(normalUViewLoc, 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(normalUProjLoc, 1, GL_FALSE, glm::value_ptr(projection));

            // Offset proporcional al AABB local de la malla (no un valor fijo),
            // para que se vea razonable tanto en un modelo diminuto como en uno enorme.
            float localDiag = glm::length(meshComp->GetMesh()->data.aabbMax - meshComp->GetMesh()->data.aabbMin);
            glUniform1f(normalULengthLoc, localDiag * NORMAL_LENGTH_PERCENT);

            if (drawNormalsForThis)
            {
                glUniform3f(normalUColorLoc, 0.0f, 1.0f, 0.0f);
                meshComp->GetMesh()->data.DrawNormals();
            }
            if (drawFaceNormalsForThis)
            {
                glUniform3f(normalUColorLoc, 1.0f, 0.2f, 1.0f);
                meshComp->GetMesh()->data.DrawFaceNormals();
            }
            glUseProgram(shaderProgram);
        }
    }

    // === RESALTADO DE LA SELECCION ===
    // Se vuelve a dibujar el objeto seleccionado (y sus hijos) en wireframe naranja, encima del modelo.
    if (selected && selected->IsActiveInHierarchy())
    {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glEnable(GL_POLYGON_OFFSET_LINE);
        glPolygonOffset(-1.0f, -1.0f);   // acerca las lineas a la camara para que no se mezclen con las caras
        glUniform1i(uUnlitLoc, 1);   // sin luz: el mismo naranja por todos los lados
        glUniform3f(uColorLoc, 1.0f, 0.6f, 0.0f);
        DrawSelectionWireframe(*selected);
        glUniform1i(uUnlitLoc, 0);
        glDisable(GL_POLYGON_OFFSET_LINE);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }

    // Descartados = los que se verian (con malla y activos) menos los dibujados.
    std::vector<GameObject*> objects;
    scene.GetAllObjects(objects);
    int visible = 0;
    for (const GameObject* go : objects)
        if (go->HasMesh() && go->IsActiveInHierarchy()) ++visible;
    stats.culled = visible - stats.drawn;

    // === DEBUG DRAW ===
    if (showOctree && scene.octree.GetRoot())
        AddOctreeBoxes(*scene.octree.GetRoot());
    if (showCameraFrustums)
    {
        for (const GameObject* go : objects)
        {
            const auto* cam = static_cast<const ComponentCamera*>(go->GetComponent(Component::Type::Camera));
            if (!cam || !cam->active || !go->IsActiveInHierarchy()) continue;
            const glm::vec3 color = cam->cullingCamera ? glm::vec3(1.0f, 0.5f, 0.0f) : glm::vec3(1.0f, 1.0f, 0.2f);
            AddFrustum(cam->GetProjection(aspect) * CameraViewFromWorld(go->worldMatrix), color);
        }
    }
    if (showPickRay && hasPickRay)
        AddLine(pickRayFrom, pickRayTo, glm::vec3(1.0f, 0.2f, 0.2f));
    FlushLines(projection * view);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return stats;
}
