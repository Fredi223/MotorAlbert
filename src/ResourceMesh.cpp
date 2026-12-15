#include "ResourceMesh.h"

#include "MeshImporter.h"

bool ResourceMesh::LoadInMemory()
{
    data = Mesh{};
    if (!MeshImporter::Load(libraryPath, data)) return false;
    data.SetupMesh();
    return true;
}

void ResourceMesh::UnloadFromMemory()
{
    data.Destroy();
}
