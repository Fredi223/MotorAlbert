#include "ComponentRotator.h"

#include "ComponentTransform.h"
#include "GameObject.h"
#include "JsonHelpers.h"

void ComponentRotator::Update(float dt)
{
    // El giro de este frame (en sus ejes locales) se compone con la rotacion que ya tenia.
    ComponentTransform* t = owner->transform;
    const glm::quat step = glm::quat(glm::radians(degreesPerSecond * dt));
    t->rotation = glm::normalize(t->rotation * step);
}

std::unique_ptr<Component> ComponentRotator::Clone(GameObject* newOwner) const
{
    auto copy = std::make_unique<ComponentRotator>(*this);
    copy->owner = newOwner;
    return copy;
}

bool ComponentRotator::Equals(const Component& other) const
{
    const auto& o = static_cast<const ComponentRotator&>(other);
    return active == o.active && degreesPerSecond == o.degreesPerSecond;
}

void ComponentRotator::Save(nlohmann::json& j) const
{
    j["degreesPerSecond"] = Vec3ToJson(degreesPerSecond);
}

void ComponentRotator::Load(const nlohmann::json& j)
{
    degreesPerSecond = Vec3FromJson(j.value("degreesPerSecond", nlohmann::json()), degreesPerSecond);
}
