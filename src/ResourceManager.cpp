#include "ResourceManager.h"
#include "ResourceMesh.h"
#include "ResourceTexture.h"
#include <random>
#include <filesystem>
#include <SDL3/SDL.h>
#include "Log.h"

std::string ResourceManager::GetBaseDir() {
    const char* base = SDL_GetBasePath();   // p.ej. "C:/.../build/Debug/"
    if (!base) return std::string();

    return std::filesystem::path(base).generic_string();

}

void ResourceManager::Init() const {
    std::error_code ec;
    for (const char* folder : { "Library/Meshes", "Library/Textures", "Library/Models" }) {
        std::filesystem::create_directories(GetBaseDir() + folder, ec);
    }
    LOG("Library preparada en %sLibrary/", GetBaseDir().c_str());
}

std::string ResourceManager::GenLibraryPath(Resource::Type type, UID uid) {
    const std::string name = std::to_string(uid);
    switch (type) {
    case Resource::Type::Texture: return GetBaseDir() + "Library/Textures/" + name + ".dds";
    case Resource::Type::Mesh:    return GetBaseDir() + "Library/Meshes/" + name + ".mesh";
    case Resource::Type::Model:   return GetBaseDir() + "Library/Models/" + name + ".model";
    default:                      return std::string();
    }
}

UID ResourceManager::GenerateUID() {
    static std::mt19937 generator(std::random_device{}());
    std::uniform_int_distribution<UID> dist(1, UINT32_MAX);

    UID uid;
    do { uid = dist(generator); } while (resources.count(uid) > 0);  // evita repetidos
    return uid;
}

Resource* ResourceManager::CreateNewResource(Resource::Type type, UID uid) {
    if (uid == 0) uid = GenerateUID();

    std::unique_ptr<Resource> resource;
    switch (type) {
    case Resource::Type::Texture: resource = std::make_unique<ResourceTexture>(uid); break;
    case Resource::Type::Mesh:    resource = std::make_unique<ResourceMesh>(uid);    break;
    default: return nullptr;
    }

    Resource* ptr = resource.get();          // guardamos el puntero antes de mover
    resources[uid] = std::move(resource);    // el map pasa a ser el dueño
    ptr->SetLibraryFile(GenLibraryPath(type, uid));   // cada recurso sabe d¨®nde est¨¢ su fichero
    return ptr;
}

Resource* ResourceManager::RequestResource(UID uid) {
    auto it = resources.find(uid);
    if (it == resources.end()) return nullptr;              // no existe
    if (!it->second->LoadToMemory()) return nullptr;        // no se ha podido cargar
    return it->second.get();
}

void ResourceManager::ReleaseResource(UID uid) {
    auto it = resources.find(uid);
    if (it != resources.end()) it->second->ReleaseFromMemory();
}

Resource* ResourceManager::GetResource(UID uid) const {
    auto it = resources.find(uid);
    return it != resources.end() ? it->second.get() : nullptr;
}