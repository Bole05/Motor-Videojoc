#pragma once

#include "Resource.h"
#include "Texture.h"
#include <string>

// Recurso de textura: envuelve una Texture (OpenGL) y la carga desde Library cuando alguien la usa
class ResourceTexture : public Resource {
public:
    explicit ResourceTexture(UID uid) : Resource(uid, Type::Texture) {}

    Texture& GetTexture() { return texture; }
    const Texture& GetTexture() const { return texture; }

    // Convierte una imagen cualquiera (png, jpg, tga...) a DDS y la guarda en libraryPath
    static bool ImportToLibrary(const std::string& assetPath, const std::string& libraryPath);

protected:
    bool LoadInMemory() override;
    void UnloadFromMemory() override;

private:
    Texture texture;
};