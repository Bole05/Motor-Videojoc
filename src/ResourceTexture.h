#pragma once

#include "Resource.h"
#include "Texture.h"

// Recurso de textura: envuelve una Texture (OpenGL) y la carga desde Library cuando alguien la usa
class ResourceTexture : public Resource {
public:
    explicit ResourceTexture(UID uid) : Resource(uid, Type::Texture) {}

    Texture& GetTexture() { return texture; }
    const Texture& GetTexture() const { return texture; }

protected:
    bool LoadInMemory() override;
    void UnloadFromMemory() override;

private:
    Texture texture;
};