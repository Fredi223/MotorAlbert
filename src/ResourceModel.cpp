#include "ResourceModel.h"

bool ResourceModel::LoadInMemory()
{
    root = ModelNodeData{};
    return LoadModelFile(libraryPath, root);
}

void ResourceModel::UnloadFromMemory()
{
    root = ModelNodeData{};
}
