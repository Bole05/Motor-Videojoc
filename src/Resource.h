#pragma once

#include <cstdint>
#include <string>

using UID = uint32_t;

// Base de los recursos (malla, textura, modelo).
class Resource {
public:
    enum class Type { Texture, Mesh, Model, Unknown };

    Resource(UID uid, Type type) : uid(uid), type(type) {}
    virtual ~Resource() = default;

    Resource(const Resource&) = delete;
    Resource& operator=(const Resource&) = delete;

    UID  GetUID()  const { return uid; }
    Type GetType() const { return type; }

    // Rutas del asset original y del fichero en Library
    const std::string& GetAssetsFile()  const { return assetsFile; }
    const std::string& GetLibraryFile() const { return libraryFile; }
    //Convertir en el formato necesario para la memória
    void SetAssetsFile(const std::string& p) { assetsFile = p; }
    void SetLibraryFile(const std::string& p) { libraryFile = p; }

    // Contador de referencias: carga con el primero, libera con el ultimo
    bool LoadToMemory() {
        if (referenceCount == 0) loaded = LoadInMemory();
        if (loaded) ++referenceCount;
        return loaded;
    }
    void ReleaseFromMemory() {
        if (referenceCount > 0 && --referenceCount == 0) {
            UnloadFromMemory();
            loaded = false;
        }
    }

    bool IsLoadedToMemory() const { return loaded; }
    unsigned int GetReferenceCount() const { return referenceCount; }

protected:
    // Carga desde Library / liberacion de cada tipo
    virtual bool LoadInMemory() = 0;
    virtual void UnloadFromMemory() = 0;

    UID uid = 0;
    Type type = Type::Unknown;
    std::string assetsFile;
    std::string libraryFile;
    unsigned int referenceCount = 0;
    bool loaded = false;
};