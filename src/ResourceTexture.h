#pragma once

#include "Resource.h"
#include "Texture.h"
#include <string>

// Opciones de importado de una textura (se guardan en el .meta)
struct TextureImportOptions {
    int filter = 2;       // 0 nearest, 1 linear, 2 mipmaps (trilineal)
    int wrap = 0;         // 0 repeat, 1 clamp, 2 mirror
    bool flipX = false;   // se aplican al convertir a DDS
    bool flipY = false;
};

// Textura cargada desde Library (.dds)
class ResourceTexture : public Resource {
public:
    explicit ResourceTexture(UID uid) : Resource(uid, Type::Texture) {}

    Texture& GetTexture() { return texture; }
    const Texture& GetTexture() const { return texture; }

    // Convierte una imagen a DDS en Library
    static bool ImportToLibrary(const std::string& assetPath, const std::string& libraryPath,
                                const TextureImportOptions& options);

    TextureImportOptions options;
    void ApplyOptions();   // filtro y wrap en OpenGL
    bool Reload();         // vuelve a leer el .dds si esta en memoria

protected:
    bool LoadInMemory() override;
    void UnloadFromMemory() override;

private:
    Texture texture;
};