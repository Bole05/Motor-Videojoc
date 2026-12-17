#include "ResourceTexture.h"
#include <IL/il.h>
#include "Log.h"

bool ResourceTexture::ImportToLibrary(const std::string& assetPath, const std::string& libraryPath) {
    Texture::InitDevIL();

    ILuint image = 0;
    ilGenImages(1, &image);
    ilBindImage(image);

    bool ok = ilLoadImage(assetPath.c_str());
    if (ok) {
        ilSetInteger(IL_DXTC_FORMAT, IL_DXT5);   // DXT5
        ilEnable(IL_FILE_OVERWRITE);
        ok = ilSave(IL_DDS, libraryPath.c_str());
    }
    if (!ok) {
        LOG("Textura: no se ha podido convertir '%s' a DDS (error 0x%X)",
            assetPath.c_str(), (unsigned)ilGetError());
    }

    ilDeleteImages(1, &image);
    return ok;
}

bool ResourceTexture::LoadInMemory() {
    return texture.Load(libraryFile);
}

void ResourceTexture::UnloadFromMemory() {
    texture.CleanUp();
}