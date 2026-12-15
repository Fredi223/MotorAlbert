#include "Resource.h"

const char* Resource::TypeName(Type type)
{
    switch (type)
    {
    case Type::Mesh:    return "Mesh";
    case Type::Texture: return "Texture";
    default:            return "Model";
    }
}
