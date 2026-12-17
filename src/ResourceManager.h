#pragma once

#include "Resource.h"
#include "ResourceTexture.h"
#include "ResourceModel.h"
#include <memory>
#include <unordered_map>
#include <string>
#include <vector>

// Gestiona todos los recursos; el resto los pide por UID.
class ResourceManager {
public:
    // Crea Library/ y escanea assets/
    void Init();

    // Carpeta del ejecutable (termina en /)
    static std::string GetBaseDir();
    static std::string GenLibraryPath(Resource::Type type, UID uid);

    static std::string ToRelative(const std::string& absolutePath);

    // Importa un asset (ruta relativa) a Library y crea su .meta. 0 si falla.
    // Tambien sirve para reimportar con otras opciones.
    UID ImportFile(const std::string& assetPath);

    // Si el asset ya esta importado y al dia, solo lo registra
    UID ImportOrRegister(const std::string& assetPath);

    // UID del asset (0 si no esta)
    UID Find(const std::string& assetPath) const;

    static Resource::Type TypeFromExtension(const std::string& path);

    static std::string ToAbsolute(const std::string& relativePath);

    static std::string MetaPath(const std::string& assetPath) { return assetPath + ".meta"; }

    // uid = 0 -> UID nuevo
    Resource* CreateNewResource(Resource::Type type, UID uid = 0);

    // Carga si hace falta y suma una referencia
    Resource* RequestResource(UID uid);

    // Resta una referencia (a 0 se descarga)
    void ReleaseResource(UID uid);

    // Sin cargar ni contar
    Resource* GetResource(UID uid) const;

    // Recursos de un asset (modelo + submallas)
    std::vector<UID> ResourcesOfAsset(const std::string& assetPath) const;

    bool IsAssetInUse(const std::string& assetPath) const;
    // Borra asset, .meta y Library (si no esta en uso)
    bool DeleteAsset(const std::string& assetPath);

    // Copia a assets/ si esta fuera (modelos con sus texturas) e importa. Devuelve la ruta relativa.
    std::string ImportExternalFile(const std::string& sourcePath);

    const std::unordered_map<UID, std::unique_ptr<Resource>>& GetResources() const { return resources; }

    void CleanUp() { resources.clear(); instance = nullptr; }

    // Acceso global (nullptr fuera de Init/CleanUp)
    static ResourceManager* Instance() { return instance; }
private:
    UID GenerateUID();

    std::unordered_map<UID, std::unique_ptr<Resource>> resources;
    static inline ResourceManager* instance = nullptr;

    std::string CopyIntoAssets(const std::string& sourcePath) const;
    static std::vector<std::string> FindModelTextures(const std::string& absModelPath);

    struct MetaData {
        UID uid = 0;
        Resource::Type type = Resource::Type::Unknown;
        long long modified = 0;
        std::vector<UID> meshes;
        TextureImportOptions textureOptions;
        ModelImportOptions modelOptions;
    };
    static void ApplyMetaOptions(Resource& resource, const MetaData& meta);
    static bool ReadMeta(const std::string& assetPath, MetaData& out);
    static bool IsUpToDate(const std::string& assetPath, const MetaData& meta);
    void RegisterFromMeta(const std::string& assetPath, const MetaData& meta);
    void ScanAssets();

    bool SaveMeta(const Resource& resource, const std::vector<UID>& meshUIDs = {}) const;
    static std::vector<UID> LoadMetaMeshes(const std::string& assetPath);

    // Importa FBX/OBJ: .mesh por submalla, texturas y .model
    bool ImportModel(const std::string& assetPath, Resource& resource, std::vector<UID>& outMeshUIDs);
};