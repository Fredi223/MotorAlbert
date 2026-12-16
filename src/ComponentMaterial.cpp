#include "ComponentMaterial.h"

#include <nlohmann/json.hpp>

#include "GameObject.h"
#include "JsonHelpers.h"
#include "Logger.h"
#include "ResourceManager.h"
#include "ResourceTexture.h"

ComponentMaterial::~ComponentMaterial()
{
    SetTexture(0);
}

void ComponentMaterial::SetTexture(uint64_t uid)
{
    ResourceManager* resources = ResourceManager::Instance();
    if (!resources) return;
    ResourceTexture* newTexture = uid ? static_cast<ResourceTexture*>(resources->RequestResource(uid, Resource::Type::Texture)) : nullptr;
    if (texture) resources->ReleaseResource(texture->uid);
    texture = newTexture;
}

uint64_t ComponentMaterial::GetTextureUid() const
{
    return texture ? texture->uid : 0;
}

std::unique_ptr<Component> ComponentMaterial::Clone(GameObject* newOwner) const
{
    auto copy = std::make_unique<ComponentMaterial>(newOwner);
    copy->active = active;
    copy->SetTexture(GetTextureUid());   // la copia pide la textura: una referencia mas
    copy->color = color;
    return copy;
}

bool ComponentMaterial::Equals(const Component& other) const
{
    const auto& o = static_cast<const ComponentMaterial&>(other);
    return active == o.active && texture == o.texture && color == o.color;
}

void ComponentMaterial::Save(nlohmann::json& j) const
{
    j["texture"] = GetTextureUid();
    j["color"] = Vec3ToJson(color);
}

void ComponentMaterial::Load(const nlohmann::json& j)
{
    const uint64_t uid = j.value("texture", uint64_t(0));
    if (uid != 0)
    {
        SetTexture(uid);
        if (!texture) Console::LogError("Escena: %s usa una textura que no existe (UID %llu)", owner->name.c_str(), (unsigned long long)uid);
    }
    color = glm::clamp(Vec3FromJson(j.value("color", nlohmann::json()), glm::vec3(1.0f)), 0.0f, 1.0f);
}
