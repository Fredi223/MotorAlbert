#include "Component.h"

const char* Component::TypeName(Type type)
{
    switch (type)
    {
    case Type::Transform: return "Transform";
    case Type::Mesh:      return "Mesh";
    case Type::Material:  return "Material";
    case Type::Camera:    return "Camera";
    case Type::Rotator:   return "Rotator";
    default:              return "?";
    }
}

Component::Type Component::TypeFromName(const std::string& name)
{
    for (int i = 0; i < int(Type::Count); ++i)
        if (name == TypeName(Type(i))) return Type(i);
    return Type::Count;
}
