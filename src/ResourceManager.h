#pragma once

#include "Resource.h"
#include <memory>
#include <unordered_map>
#include <string>
#include <vector>



// Dueño de todos los recursos del motor. Los demás los piden por UID, nunca los copian.
class ResourceManager {
public:
    // Crea las carpetas de Library/ si no existen (llamar al arrancar)
    void Init();

    // Carpeta del ejecutable, terminada en '/' (ah¨ª est¨¢n assets/ y Library/)
    static std::string GetBaseDir();
    // Ruta del fichero en Library/ que corresponde a un recurso
    static std::string GenLibraryPath(Resource::Type type, UID uid);

    // "C:/.../build/Debug/assets/Lenna.png" -> "assets/Lenna.png"
    static std::string ToRelative(const std::string& absolutePath);

// Importa un fichero de assets/ (ruta relativa, p.ej. "assets/Lenna.png"):
// crea su fichero en Library/ y su .meta. Devuelve el UID (0 si falla).
    UID ImportFile(const std::string& assetPath);

// Igual que ImportFile, pero si el asset ya está importado y al día, solo lo registra
// (sin convertir nada). Es lo que se usa al arrancar.
    UID ImportOrRegister(const std::string& assetPath);

    // UID del recurso que viene de ese fichero de assets/ (0 si no est¨¢ registrado)
    UID Find(const std::string& assetPath) const;

    // Tipo de recurso seg¨²n la extensi¨®n (.png -> Texture, .fbx -> Model...)
    static Resource::Type TypeFromExtension(const std::string& path);

    // "assets/Lenna.png" -> "C:/.../build/Debug/assets/Lenna.png"
    static std::string ToAbsolute(const std::string& relativePath);

    // "assets/Lenna.png" -> "assets/Lenna.png.meta"
    static std::string MetaPath(const std::string& assetPath) { return assetPath + ".meta"; }

    // Crea un recurso vacío del tipo indicado (uid = 0 -> genera uno nuevo)
    Resource* CreateNewResource(Resource::Type type, UID uid = 0);

    // Pide un recurso para usarlo: lo carga si hace falta y suma 1 al contador
    Resource* RequestResource(UID uid);

    // Deja de usar un recurso: resta 1 al contador (si llega a 0 se libera)
    void ReleaseResource(UID uid);

    // Consulta un recurso sin cargarlo ni tocar el contador (para el Inspector, por ejemplo)
    Resource* GetResource(UID uid) const;

    // todos los recursos que salen de un asset (un modelo: el modelo + sus submallas)
    std::vector<UID> ResourcesOfAsset(const std::string& assetPath) const;

    // true si alguno de esos recursos lo está usando la escena (contador > 0)
    bool IsAssetInUse(const std::string& assetPath) const;
    // Borra el asset, su .meta, sus ficheros de Library y sus recursos del mapa.
    // No hace nada si está en uso. Devuelve true si se ha borrado.
    bool DeleteAsset(const std::string& assetPath);

    // importa un fichero que puede estar FUERA del motor (arrastrado desde el Escritorio...).
    // Si no está en assets/, primero lo copia allí (un modelo, también sus texturas).
    // Devuelve su ruta relativa ("assets/casa.fbx"), o "" si no se ha podido.
    std::string ImportExternalFile(const std::string& sourcePath);

    // Para el panel de Assets: todos los recursos registrados (solo lectura)
    const std::unordered_map<UID, std::unique_ptr<Resource>>& GetResources() const { return resources; }

    // Libera todos los recursos (llamar antes de destruir el contexto de OpenGL)
    void CleanUp() { resources.clear(); instance = nullptr; }

    // El ResourceManager del motor (lo pone Init). Para las clases que no tienen acceso al
    // Renderer, como Geometria. nullptr antes de Init o después de CleanUp.
    static ResourceManager* Instance() { return instance; }
private:
    UID GenerateUID();

    std::unordered_map<UID, std::unique_ptr<Resource>> resources;
    static inline ResourceManager* instance = nullptr;
   
    std::string CopyIntoAssets(const std::string& sourcePath) const;
    static std::vector<std::string> FindModelTextures(const std::string& absModelPath);   // en ModelImporter.cpp

    // escanear assets/ al arrancar
    struct MetaData {                  // todo lo que hay en un .meta
        UID uid = 0;
        Resource::Type type = Resource::Type::Unknown;
        long long modified = 0;
        std::vector<UID> meshes;       // solo modelos
    };
    static bool ReadMeta(const std::string& assetPath, MetaData& out);
    static bool IsUpToDate(const std::string& assetPath, const MetaData& meta);   // ¿Library está al día?
    void RegisterFromMeta(const std::string& assetPath, const MetaData& meta);   // crear sin cargar
    void ScanAssets();

    // (meshUIDs: solo para modelos, los UIDs de sus submallas)
    bool SaveMeta(const Resource& resource, const std::vector<UID>& meshUIDs = {}) const;
    static bool LoadMeta(const std::string& assetPath, UID& outUID, Resource::Type& outType);
    static std::vector<UID> LoadMetaMeshes(const std::string& assetPath);

    // Importa un FBX/OBJ: un .mesh por submalla, sus texturas y el .model (ModelImporter.cpp)
    bool ImportModel(const std::string& assetPath, Resource& resource, std::vector<UID>& outMeshUIDs);
};