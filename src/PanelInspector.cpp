#include "Editor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <glm/gtc/type_ptr.hpp>

#include "imgui.h"
#include "Logger.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "ResourceMesh.h"
#include "ResourceTexture.h"
#include "Scene.h"

// UI de cada componente. Viven aqui (en el editor) y no en los componentes para que el motor no
// dependa de ImGui. Devuelven true si el cambio afecta al octree (hay que reconstruirlo).

bool Editor::DrawTransform(GameObject& go)
{
    // Se edita el transform LOCAL (relativo al padre). Las matrices y AABB de mundo de el y de
    // sus hijos se recalculan antes de dibujar (Scene::UpdateTransforms).
    ComponentTransform& transform = *go.transform;
    bool changed = false;

    changed |= ImGui::DragFloat3("Position", glm::value_ptr(transform.position), 0.1f);

    // La rotacion se guarda como cuaternion y se edita en grados (ver rotationEuler en Editor.h).
    if (rotationEulerOwner != &go || rotationEulerQuat != transform.rotation)
    {
        rotationEuler = transform.GetEulerDegrees();
        rotationEulerOwner = &go;
    }
    if (ImGui::DragFloat3("Rotation", glm::value_ptr(rotationEuler), 0.5f))
    {
        transform.SetEulerDegrees(rotationEuler);
        changed = true;
    }
    rotationEulerQuat = transform.rotation;

    if (ImGui::DragFloat3("Scale", glm::value_ptr(transform.scale), 0.05f))
    {
        // Escala 0 haria la matriz no invertible (el reparent la invierte). Se conserva el signo:
        // una escala negativa (espejo) es valida.
        for (int i = 0; i < 3; ++i)
            if (std::abs(transform.scale[i]) < 0.001f)
                transform.scale[i] = std::copysign(0.001f, transform.scale[i]);
        changed = true;
    }
    if (ImGui::Button("Reset Transform"))
    {
        transform.Reset();
        changed = true;
    }

    // Mientras se arrastra, el octree se reconstruye en cada frame que el objeto se mueve: si no,
    // seguiria en sus hojas antiguas y el culling o el picking lo perderian. Es barato (una pasada
    // por los objetos con malla).
    return changed;
}

// Nombre del recurso para mostrarlo en el Inspector.
static const char* ResourceName(const ResourceManager& resources, uint64_t uid)
{
    const Resource* e = resources.Find(uid);
    return e ? e->name.c_str() : "<sin recurso>";
}

// Desplegable con los recursos de un tipo, que ademas acepta un recurso arrastrado (desde el panel
// Resources o Assets). Devuelve true si se ha elegido otro; chosen = su UID (0 = ninguno).
static bool ResourcePicker(const char* label, Resource::Type type, uint64_t current,
    const ResourceManager& resources, uint64_t& chosen)
{
    bool picked = false;
    const char* preview = current ? ResourceName(resources, current) : "<none>";
    if (ImGui::BeginCombo(label, preview, ImGuiComboFlags_HeightLarge))
    {
        if (ImGui::Selectable("<none>", current == 0)) { chosen = 0; picked = true; }
        for (const auto& [uid, resource] : resources.Entries())
        {
            const Resource& entry = *resource;
            if (entry.type != type) continue;
            ImGui::PushID(&entry);
            // Los cargados en memoria se marcan con sus referencias.
            const std::string text = entry.IsLoadedToMemory()
                ? entry.name + "  [" + std::to_string(entry.referenceCount) + " refs]"
                : entry.name;
            if (ImGui::Selectable(text.c_str(), uid == current)) { chosen = uid; picked = true; }
            if (uid == current) ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(Editor::DND_RESOURCE))
        {
            uint64_t uid = 0;
            std::memcpy(&uid, payload->Data, sizeof(uid));
            const Resource* e = resources.Find(uid);
            if (e && e->type == type) { chosen = uid; picked = true; }
            else Console::LogError("Ese recurso no es de tipo %s", type == Resource::Type::Mesh ? "malla" : "textura");
        }
        ImGui::EndDragDropTarget();
    }
    return picked && chosen != current;
}

// Devuelve true si cambia la malla (cambia el AABB: hay que reconstruir el octree).
static bool DrawMesh(ComponentMesh& comp, const GameObject& go, const Renderer& renderer, ResourceManager& resources)
{
    bool changed = false;
    uint64_t chosen = 0;
    if (ResourcePicker("Mesh", Resource::Type::Mesh, comp.GetMeshUid(), resources, chosen))
    {
        comp.SetMesh(chosen);   // la anterior se descarga si era su ultima referencia
        Console::LogInfo("Malla de %s: %s", go.name.c_str(), chosen ? ResourceName(resources, chosen) : "<none>");
        changed = true;
    }

    if (!comp.GetMesh())
    {
        ImGui::TextDisabled("Sin malla asignada");
        return changed;
    }

    const ResourceMesh& resource = *comp.GetMesh();
    const Mesh& mesh = resource.data;
    ImGui::TextDisabled("UID %llu | refs: %u", (unsigned long long)resource.uid, resource.referenceCount);
    ImGui::Text("Vertices: %u | Indices: %u", mesh.vertexCount, mesh.indexCount);

    static const char* normalsModes[] = { "Use Global", "Force On", "Force Off" };
    int mode = static_cast<int>(comp.normalsMode);
    if (ImGui::Combo("Normals Mode", &mode, normalsModes, IM_ARRAYSIZE(normalsModes)))
    {
        comp.normalsMode = static_cast<ComponentMesh::NormalsMode>(mode);
        Console::LogInfo("Normales de %s: %s", go.name.c_str(), normalsModes[mode]);
    }
    ImGui::Checkbox("Face normals", &comp.showFaceNormals);
    ImGui::TextDisabled("Global Normals: %s | Face Normals: %s",
        renderer.showNormals ? "ON" : "OFF", renderer.showFaceNormals ? "ON" : "OFF");
    return changed;
}

static void DrawMaterial(ComponentMaterial& comp, const GameObject& go, ResourceManager& resources)
{
    uint64_t chosen = 0;
    if (ResourcePicker("Texture", Resource::Type::Texture, comp.GetTextureUid(), resources, chosen))
    {
        comp.SetTexture(chosen);   // la anterior se descarga si era su ultima referencia
        Console::LogInfo("Textura de %s: %s", go.name.c_str(), chosen ? ResourceName(resources, chosen) : "<none>");
    }

    ImGui::ColorEdit3("Color", &comp.color.x);

    if (!comp.GetTexture())
    {
        ImGui::TextDisabled(comp.color == glm::vec3(1.0f) ? "Sin textura y color blanco: se dibuja la checker"
                                                          : "Sin textura: se dibuja el color liso");
        return;
    }

    const ResourceTexture& tex = *comp.GetTexture();
    ImGui::TextDisabled("UID %llu | refs: %u | GL id %u", (unsigned long long)tex.uid, tex.referenceCount, tex.id);
    static const char* formats[] = { "RGBA8", "DXT1", "DXT3", "DXT5" };
    ImGui::Text("Size: %u x %u (%s)", tex.width, tex.height, formats[static_cast<int>(tex.format)]);
    ImGui::Image((ImTextureID)(intptr_t)tex.id, ImVec2(128, 128), ImVec2(0, 1), ImVec2(1, 0));
}

void Editor::DrawLensFields(ComponentCamera& lens)
{
    ImGui::DragFloat("FOV (vertical)", &lens.fovDeg, 0.5f, 1.0f, 179.0f, "%.1f deg");
    ImGui::DragFloat("Near plane", &lens.nearPlane, 0.01f, 0.001f, lens.farPlane - 0.001f, "%.3f");
    ImGui::DragFloat("Far plane", &lens.farPlane, 1.0f, lens.nearPlane + 0.001f, 100000.0f, "%.1f");
}

static void DrawCamera(ComponentCamera& comp, const GameObject& go, Scene& scene)
{
    Editor::DrawLensFields(comp);

    // Solo una culling camera a la vez: marcar esta desmarca las demas.
    if (ImGui::Checkbox("Culling camera", &comp.cullingCamera) && comp.cullingCamera)
    {
        std::vector<GameObject*> objects;
        scene.GetAllObjects(objects);
        for (GameObject* other : objects)
        {
            auto* cam = static_cast<ComponentCamera*>(other->GetComponent(Component::Type::Camera));
            if (cam && cam != &comp) cam->cullingCamera = false;
        }
        Console::LogInfo("%s hace ahora el frustum culling", go.name.c_str());
    }
    ImGui::TextDisabled("Mira hacia su -Z local. El aspecto es el del viewport.");
}

static void DrawRotator(ComponentRotator& comp)
{
    ImGui::DragFloat3("Deg / s (X Y Z)", &comp.degreesPerSecond.x, 1.0f, -3600.0f, 3600.0f, "%.1f");
    ImGui::TextDisabled("Solo gira durante Play (con el tiempo de juego).");
}

void Editor::DrawInspector()
{
    if (!showInspector) return;
    ImGui::Begin("Inspector");

    // Un objeto recien seleccionado (creado, instanciado, undo...) quita el asset del Inspector.
    if (selectedObject != lastInspectedObject)
    {
        lastInspectedObject = selectedObject;
        if (selectedObject) inspectAsset = false;
    }
    if (inspectAsset && !selectedAsset.empty())
    {
        DrawAssetInspector();
        ImGui::End();
        return;
    }
    // Sin asset en el Inspector: se sueltan su vista previa y sus opciones sin aplicar.
    SetAssetPreview(0);
    importEditFor.clear();

    if (!selectedObject)
    {
        ImGui::Text("No hay ningun objeto seleccionado");
        ImGui::End();
        return;
    }

    GameObject& go = *selectedObject;
    // Casilla Active delante del nombre, como en Unity (la tecla H hace lo mismo).
    ImGui::Checkbox("##active", &go.active);
    ImGui::SetItemTooltip("Active: desactivado no se dibuja ni se selecciona, ni el ni sus hijos");
    ImGui::SameLine();
    char nameBuf[128];
    std::snprintf(nameBuf, sizeof(nameBuf), "%s", go.name.c_str());
    if (ImGui::InputText("Name", nameBuf, sizeof(nameBuf)))
        go.name = std::string(nameBuf);
    ImGui::TextDisabled("Parent: %s | Children: %zu",
        go.parent && go.parent != &scene.root ? go.parent->name.c_str() : "<scene>", go.children.size());
    ImGui::Separator();

    // El Transform es el primer componente: todo GameObject tiene uno, no se puede desactivar ni quitar.
    if (ImGui::CollapsingHeader("Transform (local)", ImGuiTreeNodeFlags_DefaultOpen))
        scene.structureDirty |= DrawTransform(go);

    // El resto de componentes, en el orden en que se anadieron. Quitar uno se aplica al acabar el
    // bucle, para no borrar de la lista mientras se recorre.
    Component::Type toRemove = Component::Type::Count;
    for (const auto& compPtr : go.components)
    {
        Component& comp = *compPtr;
        const Component::Type type = comp.type;
        if (type == Component::Type::Transform) continue;
        ImGui::PushID(static_cast<int>(type));

        // Casilla de activo delante de la cabecera, como en Unity.
        bool enabled = comp.active;
        if (ImGui::Checkbox("##enabled", &enabled))
        {
            if (enabled) comp.Enable();
            else comp.Disable();
            // Una malla desactivada no se dibuja ni se puede seleccionar: el octree debe saberlo.
            if (type == Component::Type::Mesh) scene.structureDirty = true;
        }
        ImGui::SameLine();
        const bool open = ImGui::CollapsingHeader(Component::TypeName(type),
            ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
        if (ImGui::BeginPopupContextItem("component context"))
        {
            if (ImGui::MenuItem("Remove Component")) toRemove = type;
            ImGui::EndPopup();
        }

        if (open)
        {
            ImGui::BeginDisabled(!comp.active);
            switch (type)
            {
            case Component::Type::Mesh:     scene.structureDirty |= DrawMesh(static_cast<ComponentMesh&>(comp), go, renderer, resources); break;
            case Component::Type::Material: DrawMaterial(static_cast<ComponentMaterial&>(comp), go, resources); break;
            case Component::Type::Camera:   DrawCamera(static_cast<ComponentCamera&>(comp), go, scene); break;
            case Component::Type::Rotator:  DrawRotator(static_cast<ComponentRotator&>(comp)); break;
            default: break;
            }
            ImGui::EndDisabled();
            if (ImGui::SmallButton("Remove Component")) toRemove = type;
        }
        ImGui::PopID();
    }

    if (toRemove != Component::Type::Count)
    {
        go.RemoveComponent(toRemove);   // sus recursos se descargan solos si era la ultima referencia
        if (toRemove == Component::Type::Mesh) scene.structureDirty = true;
        Console::LogInfo("Componente %s quitado de %s", Component::TypeName(toRemove), go.name.c_str());
    }

    ImGui::Separator();
    if (ImGui::Button("Add Component", ImVec2(-FLT_MIN, 0)))
        ImGui::OpenPopup("add component");
    if (ImGui::BeginPopup("add component"))
    {
        // Desde Mesh: el Transform no se anade (ya lo tiene).
        for (int t = static_cast<int>(Component::Type::Mesh); t < static_cast<int>(Component::Type::Count); ++t)
        {
            const auto type = static_cast<Component::Type>(t);
            if (ImGui::MenuItem(Component::TypeName(type), nullptr, false, go.GetComponent(type) == nullptr))
            {
                go.CreateComponent(type);
                Console::LogInfo("Componente %s anadido a %s", Component::TypeName(type), go.name.c_str());
            }
        }
        ImGui::EndPopup();
    }

    ImGui::End();
}

// --- Inspector de un asset (seleccionado en el panel Assets) ---

void Editor::SetAssetPreview(uint64_t textureUid)
{
    ResourceTexture* newPreview = textureUid
        ? static_cast<ResourceTexture*>(resources.RequestResource(textureUid, Resource::Type::Texture)) : nullptr;
    if (assetPreview) resources.ReleaseResource(assetPreview->uid);
    assetPreview = newPreview;
}

static const char* TextureFormatName(TextureData::Format f)
{
    switch (f)
    {
    case TextureData::Format::DXT1: return "DXT1 (DDS)";
    case TextureData::Format::DXT3: return "DXT3 (DDS)";
    case TextureData::Format::DXT5: return "DXT5 (DDS)";
    default:                        return "RGBA8";
    }
}

void Editor::DrawAssetInspector()
{
    const AssetNode* node = FindAssetNode(selectedAsset);
    if (!node)
    {
        ImGui::TextDisabled("El asset ya no existe");
        return;
    }
    const uint64_t uid = resources.FindByAssetPath(selectedAsset);
    const Resource* entry = uid ? resources.Find(uid) : nullptr;

    ImGui::Text("%s", node->name.c_str());
    ImGui::TextDisabled("Assets/%s", selectedAsset.c_str());
    ImGui::Separator();

    if (node->isDirectory)
    {
        ImGui::Text("Carpeta (%zu elementos)", node->children.size());
        return;
    }
    if (!entry)
    {
        ImGui::Text(ResourceManager::PathFromUtf8(selectedAsset).extension() == ".scene" ? "Escena (.scene, JSON)" : "No importado (formato no soportado)");
        return;
    }
    ImGui::TextDisabled("UID %llu", (unsigned long long)uid);

    if (entry->type == Resource::Type::Model)
    {
        DrawModelAssetInspector(uid);
        return;
    }

    // --- Textura ---
    // Las opciones se leen del .meta al seleccionarla; se editan aqui y solo se aplican con Apply.
    if (importEditFor != selectedAsset)
    {
        importEditFor = selectedAsset;
        textureImportSaved = textureImportEdit = resources.GetTextureImportOptions(selectedAsset);
        SetAssetPreview(uid);
    }

    if (assetPreview)
    {
        ImGui::Text("Size: %ux%u | Format: %s", assetPreview->width, assetPreview->height, TextureFormatName(assetPreview->format));
        ImGui::TextDisabled("refs: %u (sin contar la vista previa)", entry->referenceCount - 1);

        // Vista previa con su proporcion, al ancho del panel (como mucho 256 px).
        const float side = std::min(256.0f, ImGui::GetContentRegionAvail().x);
        const float aspect = float(assetPreview->width) / float(std::max(1u, assetPreview->height));
        const ImVec2 size = aspect >= 1.0f ? ImVec2(side, side / aspect) : ImVec2(side * aspect, side);
        ImGui::Image((ImTextureID)(intptr_t)assetPreview->id, size, ImVec2(0, 1), ImVec2(1, 0));
    }
    else
        ImGui::TextDisabled("No se pudo cargar la textura");

    if (!ImGui::CollapsingHeader("Import Settings", ImGuiTreeNodeFlags_DefaultOpen)) return;

    static constexpr const char* filters[] = { "Linear + mipmaps", "Linear", "Nearest" };
    static constexpr const char* wraps[] = { "Repeat", "Clamp to edge", "Mirrored repeat" };
    TextureImportOptions& o = textureImportEdit;
    // Los enums van de 0 a N-1 en el mismo orden que los nombres: el combo trabaja con su indice.
    int filter = (int)o.sampler.filter;
    if (ImGui::Combo("Filter", &filter, filters, IM_ARRAYSIZE(filters))) o.sampler.filter = (TextureFilter)filter;
    int wrapS = (int)o.sampler.wrapS;
    if (ImGui::Combo("Wrap S", &wrapS, wraps, IM_ARRAYSIZE(wraps))) o.sampler.wrapS = (TextureWrap)wrapS;
    int wrapT = (int)o.sampler.wrapT;
    if (ImGui::Combo("Wrap T", &wrapT, wraps, IM_ARRAYSIZE(wraps))) o.sampler.wrapT = (TextureWrap)wrapT;

    // En los DXT solo se puede voltear en Y (DdsLoader ya invierte las filas de los bloques).
    const bool compressed = assetPreview && assetPreview->format != TextureData::Format::RGBA8;
    ImGui::BeginDisabled(compressed);
    ImGui::Checkbox("Flip X", &o.flipX);
    ImGui::EndDisabled();
    if (compressed) ImGui::SetItemTooltip("Los DDS comprimidos (DXT) no se voltean en horizontal");
    ImGui::SameLine();
    ImGui::Checkbox("Flip Y", &o.flipY);
    ImGui::TextDisabled("Se guardan en el .meta. El flip cambia los pixeles: Apply reimporta el .tex.");

    const bool dirty = !(o == textureImportSaved);
    ImGui::BeginDisabled(!dirty);
    if (ImGui::Button("Apply"))
    {
        if (resources.ApplyTextureImportOptions(selectedAsset, o))
        {
            textureImportSaved = o;
            Console::LogInfo("Import Settings aplicadas: %s", selectedAsset.c_str());
        }
        else
            Console::LogError("No se pudieron aplicar las Import Settings de %s", selectedAsset.c_str());
    }
    ImGui::SameLine();
    if (ImGui::Button("Revert")) o = textureImportSaved;
    ImGui::EndDisabled();
    if (dirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "Cambios sin aplicar");
    }
}

void Editor::DrawModelAssetInspector(uint64_t modelUid)
{
    if (importEditFor != selectedAsset)
    {
        importEditFor = selectedAsset;
        modelImportSaved = modelImportEdit = resources.GetModelImportOptions(selectedAsset);
        SetAssetPreview(0);
    }

    // Lo que trae el archivo, y sus mallas con sus UIDs.
    const ResourceManager::ModelInfo info = resources.GetModelInfo(selectedAsset);
    std::vector<const Resource*> meshes;
    for (const auto& [meshUid, e] : resources.Entries())
        if (e->type == Resource::Type::Mesh && e->assetPath == selectedAsset) meshes.push_back(e.get());
    ImGui::Text("Modelo (FBX): %zu mallas, %d nodos", meshes.size(), info.nodes);
    ImGui::Text("En el archivo: %d camaras, %d luces", info.cameras, info.lights);
    if (ImGui::TreeNode("meshes", "Mallas (%zu)", meshes.size()))
    {
        for (const Resource* e : meshes)
        {
            const std::string meshName = e->name.substr(std::min(e->name.size(), selectedAsset.size() + 1));
            ImGui::BulletText("%s", meshName.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("UID %llu", (unsigned long long)e->uid);
        }
        ImGui::TreePop();
    }

    if (!ImGui::CollapsingHeader("Import Settings", ImGuiTreeNodeFlags_DefaultOpen)) return;

    ModelImportOptions& o = modelImportEdit;
    if (ImGui::DragFloat("Global scale", &o.globalScale, 0.01f, 0.001f, 1000.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp))
        o.globalScale = std::max(0.001f, o.globalScale);
    static constexpr const char* axes[] = { "Y up (sin giro)", "Z up (-90 en X)", "Custom" };
    int axis = (int)o.axis;
    if (ImGui::Combo("Axis", &axis, axes, IM_ARRAYSIZE(axes))) o.axis = (ModelImportOptions::Axis)axis;
    if (o.axis == ModelImportOptions::Axis::Custom)
        ImGui::DragFloat3("Rotation (deg)", glm::value_ptr(o.customRotation), 0.5f);
    ImGui::Checkbox("Ignore cameras", &o.ignoreCameras);
    ImGui::SameLine();
    ImGui::Checkbox("Ignore lights", &o.ignoreLights);
    ImGui::TextDisabled("Sin ignorar: una camara es un GameObject con Camera (su FOV,\n"
        "near y far) y una luz un GameObject vacio (el motor no tiene luces).");
    ImGui::TextDisabled("Se guardan en el .meta. Apply reimporta el .model (las mallas no\n"
        "cambian). Los objetos ya instanciados no cambian: solo los nuevos.");

    const bool dirty = !(o == modelImportSaved);
    ImGui::BeginDisabled(!dirty);
    if (ImGui::Button("Apply"))
    {
        if (resources.ApplyModelImportOptions(selectedAsset, o))
        {
            modelImportSaved = o;
            Console::LogInfo("Import Settings aplicadas: %s (vuelve a instanciarlo para verlas)", selectedAsset.c_str());
        }
        else
            Console::LogError("No se pudieron aplicar las Import Settings de %s", selectedAsset.c_str());
    }
    ImGui::SameLine();
    if (ImGui::Button("Revert")) o = modelImportSaved;
    ImGui::EndDisabled();
    if (dirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "Cambios sin aplicar");
    }

    ImGui::Separator();
    if (ImGui::Button("Instantiate", ImVec2(-FLT_MIN, 0)))
    {
        if (GameObject* model = scene.InstantiateModel(modelUid, resources))
        {
            selectedObject = model;   // el Inspector pasa al objeto nuevo
            revealSelection = true;
        }
    }
}
