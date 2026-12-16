#include "ResourceTexture.h"

bool ResourceTexture::LoadInMemory() {
    return texture.Load(libraryFile);
}

void ResourceTexture::UnloadFromMemory() {
    texture.CleanUp();
}