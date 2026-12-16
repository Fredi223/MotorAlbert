#include "ComponentMesh.h"

#include <nlohmann/json.hpp>

#include "GameObject.h"
#include "Logger.h"
#include "ResourceManager.h"
#include "ResourceMesh.h"

ComponentMesh::~ComponentMesh()
{
    SetMesh(0);
}

void ComponentMesh::SetMesh(uint64_t uid)
{
    ResourceManager* resources = ResourceManager::Instance();
    if (!resources) return;
    // Primero se pide la nueva: si es la misma, no llega a descargarse entre medias.
    ResourceMesh* newMesh = uid ? static_cast<ResourceMesh*>(resources->RequestResource(uid, Resource::Type::Mesh)) : nullptr;
    if (mesh) resources->ReleaseResource(mesh->uid);
    mesh = newMesh;
}

uint64_t ComponentMesh::GetMeshUid() const
{
    return mesh ? mesh->uid : 0;
}

std::unique_ptr<Component> ComponentMesh::Clone(GameObject* newOwner) const
{
    auto copy = std::make_unique<ComponentMesh>(newOwner);
    copy->active = active;
    copy->SetMesh(GetMeshUid());   // la copia pide la malla: una referencia mas
    copy->normalsMode = normalsMode;
    copy->showFaceNormals = showFaceNormals;
    return copy;
}

bool ComponentMesh::Equals(const Component& other) const
{
    const auto& o = static_cast<const ComponentMesh&>(other);
    return active == o.active && mesh == o.mesh && normalsMode == o.normalsMode && showFaceNormals == o.showFaceNormals;
}

// De una malla basta con guardar el UID de su recurso: al cargar se pide al ResourceManager.
void ComponentMesh::Save(nlohmann::json& j) const
{
    j["mesh"] = GetMeshUid();
    j["normalsMode"] = int(normalsMode);
    j["showFaceNormals"] = showFaceNormals;
}

void ComponentMesh::Load(const nlohmann::json& j)
{
    const uint64_t uid = j.value("mesh", uint64_t(0));
    if (uid != 0)
    {
        SetMesh(uid);
        if (!mesh) Console::LogError("Escena: %s usa una malla que no existe (UID %llu)", owner->name.c_str(), (unsigned long long)uid);
    }
    const int mode = j.value("normalsMode", 0);
    normalsMode = (mode >= 0 && mode <= NM_ForceOff) ? NormalsMode(mode) : NM_UseGlobal;
    showFaceNormals = j.value("showFaceNormals", false);
}
