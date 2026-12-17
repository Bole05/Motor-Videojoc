#include "ResourceTexture.h"
#include <IL/il.h>
#include "Log.h"
#include <algorithm>
#include <utility>

namespace {

    // Voltea la imagen RGBA enlazada en DevIL
    void FlipBoundImage(bool flipX, bool flipY) {
        if (!flipX && !flipY) return;
        ilConvertImage(IL_RGBA, IL_UNSIGNED_BYTE);
        const int w = ilGetInteger(IL_IMAGE_WIDTH);
        const int h = ilGetInteger(IL_IMAGE_HEIGHT);
        ILubyte* data = ilGetData();
        if (!data || w <= 0 || h <= 0) return;

        const int rowBytes = w * 4;
        if (flipY) {
            for (int y = 0; y < h / 2; ++y) {
                std::swap_ranges(data + y * rowBytes, data + (y + 1) * rowBytes, data + (h - 1 - y) * rowBytes);
            }
        }
        if (flipX) {
            for (int y = 0; y < h; ++y) {
                ILubyte* row = data + y * rowBytes;
                for (int x = 0; x < w / 2; ++x) {
                    std::swap_ranges(row + x * 4, row + x * 4 + 4, row + (w - 1 - x) * 4);
                }
            }
        }
    }

}

bool ResourceTexture::ImportToLibrary(const std::string& assetPath, const std::string& libraryPath,
                                      const TextureImportOptions& options) {
    Texture::InitDevIL();

    ILuint image = 0;
    ilGenImages(1, &image);
    ilBindImage(image);

    bool ok = ilLoadImage(assetPath.c_str());
    if (ok) {
        FlipBoundImage(options.flipX, options.flipY);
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
    if (!texture.Load(libraryFile)) return false;
    ApplyOptions();
    return true;
}

void ResourceTexture::ApplyOptions() {
    if (!texture.IsLoaded()) return;
    static const GLint wraps[] = { GL_REPEAT, GL_CLAMP_TO_EDGE, GL_MIRRORED_REPEAT };
    const GLint wrap = wraps[std::clamp(options.wrap, 0, 2)];
    GLint minFilter = GL_LINEAR_MIPMAP_LINEAR;
    GLint magFilter = GL_LINEAR;
    if (options.filter == 0) { minFilter = GL_NEAREST; magFilter = GL_NEAREST; }
    else if (options.filter == 1) minFilter = GL_LINEAR;

    glBindTexture(GL_TEXTURE_2D, texture.GetID());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool ResourceTexture::Reload() {
    if (!IsLoadedToMemory()) return true;
    // El objeto Texture no cambia de direccion: quien lo usa ve la textura nueva
    return LoadInMemory();
}

void ResourceTexture::UnloadFromMemory() {
    texture.CleanUp();
}