#include "ResourceModel.h"

bool ResourceModel::LoadInMemory()
{
    root = ModelNodeData{};
    return ModelImporter::Load(libraryPath, root);
}

void ResourceModel::UnloadFromMemory()
{
    root = ModelNodeData{};
}
