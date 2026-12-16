#include "ResourceManager.h"
#include "ResourceMesh.h"
#include "ResourceTexture.h"
#include <random>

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