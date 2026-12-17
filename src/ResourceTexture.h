#pragma once

#include "Resource.h"
#include "Texture.h"
#include <string>

// Textura cargada desde Library (.dds)
class ResourceTexture : public Resource {
public:
    explicit ResourceTexture(UID uid) : Resource(uid, Type::Texture) {}

    Texture& GetTexture() { return texture; }
    const Texture& GetTexture() const { return texture; }

    // Convierte una imagen a DDS en Library
    static bool ImportToLibrary(const std::string& assetPath, const std::string& libraryPath);

protected:
    bool LoadInMemory() override;
    void UnloadFromMemory() override;

private:
    Texture texture;
};