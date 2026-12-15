#include "ResourceMesh.h"

#include "LibraryFormat.h"

bool ResourceMesh::LoadInMemory()
{
    data = Mesh{};
    if (!LoadMeshFile(libraryPath, data)) return false;
    data.SetupMesh();
    return true;
}

void ResourceMesh::UnloadFromMemory()
{
    data.Destroy();
}
