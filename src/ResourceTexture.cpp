#include "ResourceTexture.h"
#include <IL/il.h>
#include "Log.h"

bool ResourceTexture::ImportToLibrary(const std::string& assetPath, const std::string& libraryPath) {
    Texture::InitDevIL();                  // por si es la primera imagen que se usa

    ILuint image = 0;
    ilGenImages(1, &image);
    ilBindImage(image);

    bool ok = ilLoadImage(assetPath.c_str());          // 1. leer el original
    if (ok) {
        ilSetInteger(IL_DXTC_FORMAT, IL_DXT5);         // compresi¨®n DXT5 (admite transparencia)
        ilEnable(IL_FILE_OVERWRITE);                   // si ya existe el .dds, se sustituye
        ok = ilSave(IL_DDS, libraryPath.c_str());      // 2. guardar como DDS
    }
    if (!ok) {
        LOG("Textura: no se ha podido convertir '%s' a DDS (error 0x%X)",
            assetPath.c_str(), (unsigned)ilGetError());
    }

    ilDeleteImages(1, &image);             // liberar la imagen de RAM: solo quer¨ªamos convertirla
    return ok;
}

bool ResourceTexture::LoadInMemory() {
    return texture.Load(libraryFile);      // DevIL lee el .dds igual que un .png
}

void ResourceTexture::UnloadFromMemory() {
    texture.CleanUp();
}