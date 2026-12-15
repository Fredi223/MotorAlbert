#include "GameObject.h"

#include <cfloat>

#include <glm/gtc/type_ptr.hpp>

GameObject::GameObject()
{
    components.push_back(std::make_unique<ComponentTransform>(this));
    transform = static_cast<ComponentTransform*>(components[0].get());
}

Component* GameObject::CreateComponent(Component::Type type)
{
    if (Component* existing = GetComponent(type)) return existing;

    std::unique_ptr<Component> c;
    switch (type)
    {
    case Component::Type::Mesh:     c = std::make_unique<ComponentMesh>(this); break;
    case Component::Type::Material: c = std::make_unique<ComponentMaterial>(this); break;
    case Component::Type::Camera:   c = std::make_unique<ComponentCamera>(this); break;
    case Component::Type::Rotator:  c = std::make_unique<ComponentRotator>(this); break;
    default: return nullptr;
    }
    components.push_back(std::move(c));
    return components.back().get();
}

Component* GameObject::GetComponent(Component::Type type)
{
    for (const auto& c : components)
        if (c->type == type) return c.get();
    return nullptr;
}

const Component* GameObject::GetComponent(Component::Type type) const
{
    for (const auto& c : components)
        if (c->type == type) return c.get();
    return nullptr;
}

void GameObject::RemoveComponent(Component::Type type)
{
    if (type == Component::Type::Transform) return;
    for (size_t i = 0; i < components.size(); ++i)
    {
        if (components[i]->type == type)
        {
            components.erase(components.begin() + i);
            return;
        }
    }
}

void GameObject::Update(float dt)
{
    if (!active) return;
    for (const auto& c : components)
        if (c->active) c->Update(dt);
    for (const auto& child : children)
        child->Update(dt);
}

void GameObject::CopyDataFrom(const GameObject& src)
{
    uid = src.uid;
    name = src.name;
    active = src.active;
    components.clear();
    for (const auto& c : src.components)
        components.push_back(c->Clone(this));
    transform = static_cast<ComponentTransform*>(components[0].get());
}

bool GameObject::SameData(const GameObject& other) const
{
    if (uid != other.uid || name != other.name || active != other.active) return false;
    if (components.size() != other.components.size()) return false;
    for (size_t i = 0; i < components.size(); ++i)
    {
        const Component& a = *components[i];
        const Component& b = *other.components[i];
        if (a.type != b.type || !a.Equals(b)) return false;
    }
    return true;
}

const ComponentMesh* GameObject::ActiveMesh() const
{
    const auto* m = static_cast<const ComponentMesh*>(GetComponent(Component::Type::Mesh));
    return (m && m->active && m->GetMesh()) ? m : nullptr;
}

GLuint GameObject::ActiveTexture() const
{
    const auto* mat = static_cast<const ComponentMaterial*>(GetComponent(Component::Type::Material));
    return (mat && mat->active && mat->GetTexture()) ? mat->GetTexture()->id : 0;
}

glm::vec3 GameObject::ActiveColor() const
{
    const auto* mat = static_cast<const ComponentMaterial*>(GetComponent(Component::Type::Material));
    return (mat && mat->active) ? mat->color : glm::vec3(1.0f);
}

bool GameObject::IsActiveInHierarchy() const
{
    for (const GameObject* go = this; go; go = go->parent)
        if (!go->active) return false;
    return true;
}

bool GameObject::IsDescendantOf(const GameObject* ancestor) const
{
    for (const GameObject* go = parent; go; go = go->parent)
        if (go == ancestor) return true;
    return false;
}

glm::mat4 GameObject::ComputeWorldMatrix() const
{
    const glm::mat4 local = transform->GetMatrix();
    return parent ? parent->ComputeWorldMatrix() * local : local;
}

void GameObject::UpdateWorld(const glm::mat4& parentWorld)
{
    worldMatrix = parentWorld * transform->GetMatrix();

    const ComponentMesh* m = ActiveMesh();
    if (!m)
    {
        worldAabbMin = worldAabbMax = glm::vec3(worldMatrix[3]);
        return;
    }

    // AABB de mundo: el que envuelve las 8 esquinas del AABB local ya transformadas.
    const Mesh& mesh = m->GetMesh()->data;
    glm::vec3 minB(FLT_MAX), maxB(-FLT_MAX);
    for (int i = 0; i < 8; ++i)
    {
        const glm::vec3 corner((i & 1) ? mesh.aabbMax.x : mesh.aabbMin.x,
                               (i & 2) ? mesh.aabbMax.y : mesh.aabbMin.y,
                               (i & 4) ? mesh.aabbMax.z : mesh.aabbMin.z);
        const glm::vec3 world = glm::vec3(worldMatrix * glm::vec4(corner, 1.0f));
        minB = glm::min(minB, world);
        maxB = glm::max(maxB, world);
    }
    worldAabbMin = minB;
    worldAabbMax = maxB;
}

void GameObject::Draw(GLint uModelLoc) const
{
    const ComponentMesh* m = ActiveMesh();
    if (!m) return;
    glUniformMatrix4fv(uModelLoc, 1, GL_FALSE, glm::value_ptr(worldMatrix));
    m->GetMesh()->data.Draw();
}

static void GrowHierarchyAABB(const GameObject& go, glm::vec3& minB, glm::vec3& maxB, bool& any)
{
    if (go.HasMesh())
    {
        minB = glm::min(minB, go.worldAabbMin);
        maxB = glm::max(maxB, go.worldAabbMax);
        any = true;
    }
    for (const auto& child : go.children)
        GrowHierarchyAABB(*child, minB, maxB, any);
}

bool ComputeHierarchyAABB(const GameObject& go, glm::vec3& outMin, glm::vec3& outMax)
{
    outMin = glm::vec3(FLT_MAX);
    outMax = glm::vec3(-FLT_MAX);
    bool any = false;
    GrowHierarchyAABB(go, outMin, outMax, any);
    if (!any)
        outMin = outMax = glm::vec3(go.worldMatrix[3]);
    return any;
}
