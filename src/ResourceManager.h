#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <glad/glad.h>

#include "LibraryFormat.h"
#include "ModuleModelLoader.h"   // ModelImportOptions
#include "Resource.h"
#include "TextureLoader.h"   // TextureImportOptions

// Gestor de recursos del motor: importa los assets de Assets/ al formato propio de Library/ y carga
// los recursos desde ahi, una sola vez cada uno aunque los usen muchos GameObjects.
//
// Conteo de referencias (como Unity): cada recurso es un objeto Resource con su referenceCount. Quien lo
// usa (un componente, un snapshot del undo, la vista previa del Inspector) lo pide con RequestResource y lo
// suelta con ReleaseResource. Al pedir uno sin referencias se carga desde Library (0 -> 1) y al soltar la
// ultima se descarga (1 -> 0). Los componentes guardan el puntero que devuelve RequestResource.
//
// Cada asset tiene un .meta (JSON) a su lado con su UID y la fecha del archivo importado: si se
// borra Library/, se regenera con los mismos UIDs, y si el asset cambia, se reimporta.
class ResourceManager
{
public:
    // UIDs fijos de las primitivas (internas: se generan por codigo y se guardan en Library).
    static constexpr uint64_t UID_CUBE = 1, UID_SPHERE = 2, UID_CYLINDER = 3, UID_CONE = 4, UID_PLANE = 5;

    ResourceManager() = default;
    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;
    ~ResourceManager();

    // El gestor del motor (solo hay uno: lo crea main). Los componentes lo usan para pedir y soltar sus
    // recursos. nullptr antes de Init y despues de destruirlo.
    static ResourceManager* Instance() { return instance; }

    // baseDir: carpeta del ejecutable (UTF-8). Assets/ y Library/ van ahi. Crea Library/ si no
    // existe, genera las primitivas e importa todo Assets/.
    void Init(const std::string& baseDir);

    // Al salir, con la escena y el undo ya vacios: avisa si queda algun recurso con referencias (no
    // deberia) y lo descarga. Llamar antes de destruir el contexto de GL.
    void Shutdown();

    // Recorre Assets/ e importa lo que no este importado o haya cambiado (Init y el boton Refresh).
    // Antes quita del registro (y de Library) los assets que ya no existen en disco, borrados desde
    // fuera del motor, y devuelve sus UIDs: quien llama debe soltar las referencias que tenga a ellos.
    std::vector<uint64_t> ImportAll();

    // Importa un archivo que esta dentro de Assets/ (si no estaba importado o ha cambiado) y devuelve
    // el UID de su recurso principal: la textura o el modelo. 0 si no es un formato soportado o falla.
    uint64_t ImportAsset(const std::string& absolutePath);

    // Copia un archivo de fuera a la carpeta targetFolder de Assets/ (relativa, "" = la raiz) y lo importa
    // (drag & drop). Si es un FBX, copia tambien las texturas que encuentre junto al original. Si ya hay
    // un archivo con ese nombre en esa carpeta, se usa ese. Devuelve como ImportAsset.
    uint64_t ImportExternalFile(const std::string& absolutePath, const std::string& targetFolder = {});

    // Borra un asset: el archivo, su .meta y sus recursos de Library (un FBX: el modelo y sus mallas).
    // Devuelve los UIDs quitados del registro: quien llama debe soltar las referencias que tenga a ellos.
    std::vector<uint64_t> DeleteAsset(const std::string& assetPath);

    // UID del recurso principal de un asset (ruta relativa a Assets/). 0 si no esta importado.
    uint64_t FindByAssetPath(const std::string& assetPath) const;

    // Pide un recurso: suma una referencia y, si no estaba en memoria, lo carga de Library. nullptr si el
    // UID no existe, no es del tipo pedido o su archivo no se puede leer (entonces no cuenta la referencia).
    Resource* RequestResource(uint64_t uid, Resource::Type type);
    // Suelta una referencia pedida con RequestResource. Con la ultima, el recurso se descarga.
    void ReleaseResource(uint64_t uid);

    // Opciones de importado de una textura (ruta relativa a Assets/): las de su .meta, o las de por
    // defecto si no tiene.
    TextureImportOptions GetTextureImportOptions(const std::string& assetPath) const;
    // Guarda las opciones en el .meta y reimporta la textura. Si esta cargada se actualiza en el sitio:
    // el mismo Texture recibe el id de GL nuevo, asi que los materiales y los snapshots del undo no
    // notan nada. false si no es una textura importada o falla.
    bool ApplyTextureImportOptions(const std::string& assetPath, const TextureImportOptions& options);

    // Igual para un modelo (FBX). Reimporta el .model con los mismos UIDs; las instancias que ya estan en
    // la escena no cambian (cada GameObject guarda su propio transform), solo las nuevas.
    ModelImportOptions GetModelImportOptions(const std::string& assetPath) const;
    bool ApplyModelImportOptions(const std::string& assetPath, const ModelImportOptions& options);

    // Lo que trae el FBX segun su ultimo importado (del .meta): nodos del .model, y camaras y luces
    // del archivo (se importen o no).
    struct ModelInfo { int nodes = 0, cameras = 0, lights = 0; };
    ModelInfo GetModelInfo(const std::string& assetPath) const;

    const Resource* Find(uint64_t uid) const;
    const std::map<uint64_t, std::unique_ptr<Resource>>& Entries() const { return resources; }
    std::string AssetsDir() const;

    // Ruta relativa a Assets/ (con '/'), o vacia si el archivo no esta dentro de Assets/.
    std::string RelativeToAssets(const std::filesystem::path& file) const;

    // Rutas UTF-8 <-> filesystem (con std::string a secas, Windows usaria la codificacion ANSI).
    static std::filesystem::path PathFromUtf8(const std::string& s);
    static std::string PathToUtf8(const std::filesystem::path& p);

    static Resource::Type TypeOfExtension(const std::string& path, bool& supported);

private:
    // forced: reimporta con esas opciones (Apply en el Inspector) aunque este al dia.
    uint64_t ImportTexture(const std::filesystem::path& asset, const TextureImportOptions* forced = nullptr);
    // Si la textura esta cargada, la vuelve a leer de Library en el mismo Texture (nuevo id de GL).
    void ReloadTexture(uint64_t uid);
    uint64_t ImportModel(const std::filesystem::path& asset, const std::filesystem::path& extraTextureDir,
        const ModelImportOptions* forced = nullptr);
    std::filesystem::path LibraryFile(Resource::Type type, uint64_t uid) const;
    // Crea el recurso de ese UID si no existe (CreateNewResource de la diapositiva) y pone sus datos.
    Resource* Register(uint64_t uid, Resource::Type type, const std::string& name, const std::string& assetPath);

    std::filesystem::path assetsDir, libraryDir;
    std::map<uint64_t, std::unique_ptr<Resource>> resources;   // ordenado por UID: el panel de recursos sale estable
    // Recursos de assets borrados que alguien usaba aun: siguen vivos (los punteros de sus componentes
    // valen) hasta que se suelta su ultima referencia. Ya no se pueden pedir.
    std::map<uint64_t, std::unique_ptr<Resource>> deletedResources;

    static inline ResourceManager* instance = nullptr;
    std::map<std::string, uint64_t> byAssetPath;
};
