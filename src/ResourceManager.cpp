#include "ResourceManager.h"
#include "ResourceMesh.h"
#include "ResourceTexture.h"
#include "ResourceModel.h"
#include "Log.h"
#include <random>
#include <filesystem>
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <algorithm>
#include <cctype>

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

    // Tipo <-> texto, para escribirlo en el .meta
    const char* TypeToString(Resource::Type type) {
        switch (type) {
        case Resource::Type::Texture: return "Texture";
        case Resource::Type::Mesh:    return "Mesh";
        case Resource::Type::Model:   return "Model";
        default:                      return "Unknown";
        }
    }

    Resource::Type TypeFromString(const std::string& s) {
        if (s == "Texture") return Resource::Type::Texture;
        if (s == "Mesh")    return Resource::Type::Mesh;
        if (s == "Model")   return Resource::Type::Model;
        return Resource::Type::Unknown;
    }

    // Fecha de ¨²ltima modificaci¨®n de un fichero (para saber si ha cambiado, fase 5)
    long long FileTime(const std::string& absPath) {
        std::error_code ec;
        const auto t = fs::last_write_time(absPath, ec);
        return ec ? 0 : static_cast<long long>(t.time_since_epoch().count());
    }

} // namespace

std::string ResourceManager::GetBaseDir() {
    const char* base = SDL_GetBasePath();   // p.ej. "C:/.../build/Debug/"
    if (!base) return std::string();

    return std::filesystem::path(base).generic_string();

}

void ResourceManager::Init() {
    instance = this;
    std::error_code ec;
    for (const char* folder : { "Library/Meshes", "Library/Textures", "Library/Models" }) {
        std::filesystem::create_directories(GetBaseDir() + folder, ec);
    }
    LOG("Library preparada en %sLibrary/", GetBaseDir().c_str());
    ScanAssets();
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
    case Resource::Type::Model:   resource = std::make_unique<ResourceModel>(uid);   break;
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

Resource::Type ResourceManager::TypeFromExtension(const std::string& path) {
    std::string ext = fs::path(path).extension().string();    // ".PNG", ".fbx"...
    std::transform(ext.begin(), ext.end(), ext.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" ||
        ext == ".dds" || ext == ".bmp" || ext == ".tif" || ext == ".tiff")
        return Resource::Type::Texture;
    if (ext == ".fbx" || ext == ".obj")
        return Resource::Type::Model;
    return Resource::Type::Unknown;
}

std::string ResourceManager::ToAbsolute(const std::string& relativePath) {
    if (fs::path(relativePath).is_absolute()) return relativePath;   // ya era absoluta
    return GetBaseDir() + relativePath;
}

std::string ResourceManager::ToRelative(const std::string& absolutePath) {
    const fs::path base = fs::path(GetBaseDir()).lexically_normal().parent_path();   // sin la '/' final
    const fs::path rel = fs::path(absolutePath).lexically_normal().lexically_relative(base);
    if (rel.empty() || *rel.begin() == "..") return fs::path(absolutePath).generic_string();   // fuera de la carpeta
    return rel.generic_string();
}

bool ResourceManager::SaveMeta(const Resource& resource, const std::vector<UID>& meshUIDs) const {
    json j;
    j["uid"] = resource.GetUID();
    j["type"] = TypeToString(resource.GetType());
    j["modified"] = FileTime(ToAbsolute(resource.GetAssetsFile()));
    if (!meshUIDs.empty()) j["meshes"] = meshUIDs;   // solo los modelos

    const std::string metaFile = ToAbsolute(MetaPath(resource.GetAssetsFile()));
    std::ofstream out(metaFile);
    if (!out) {
        LOG("Meta: no se puede escribir '%s'", metaFile.c_str());
        return false;
    }
    out << j.dump(2);
    return true;
}

bool ResourceManager::LoadMeta(const std::string& assetPath, UID& outUID, Resource::Type& outType) {
    std::ifstream in(ToAbsolute(MetaPath(assetPath)));
    if (!in) return false;                               // no tiene .meta: nunca se ha importado

    const json j = json::parse(in, nullptr, false);
    if (j.is_discarded()) return false;                  // .meta roto

    outUID = j.value("uid", 0u);
    outType = TypeFromString(j.value("type", std::string()));
    return outUID != 0;
}

std::vector<UID> ResourceManager::LoadMetaMeshes(const std::string& assetPath) {
    std::ifstream in(ToAbsolute(MetaPath(assetPath)));
    if (!in) return {};
    const json j = json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.contains("meshes") || !j["meshes"].is_array()) return {};

    std::vector<UID> uids;
    for (const json& v : j["meshes"]) uids.push_back(v.is_number_unsigned() ? v.get<UID>() : 0);
    return uids;
}

UID ResourceManager::Find(const std::string& assetPath) const {
    for (const auto& [uid, resource] : resources) {
        // Ojo: las mallas de un FBX tambien vienen de "casa.fbx"; se busca solo el modelo
        if (resource->GetAssetsFile() == assetPath && resource->GetType() == TypeFromExtension(assetPath)) return uid;
    }
    return 0;
}

UID ResourceManager::ImportFile(const std::string& assetPath) {
    // 1. ?Qu¨¦ tipo de fichero es?
    const Resource::Type type = TypeFromExtension(assetPath);
    if (type == Resource::Type::Unknown) {
        LOG("Importar: tipo de fichero no soportado '%s'", assetPath.c_str());
        return 0;
    }

    // 2. ?Ya tiene UID? Primero en memoria; si no, en su .meta
    UID uid = Find(assetPath);
    if (uid == 0) {
        Resource::Type metaType = Resource::Type::Unknown;
        if (!LoadMeta(assetPath, uid, metaType) || metaType != type) uid = 0;
    }

    // 3. El recurso: se reutiliza si ya existe; si no, se crea (con el UID del .meta o uno nuevo)
    Resource* resource = GetResource(uid);
    const bool isNew = (resource == nullptr);
    if (isNew) resource = CreateNewResource(type, uid);
    if (!resource) return 0;
    resource->SetAssetsFile(assetPath);

    // 4. Convertir el original al formato propio de Library/
    bool ok = false;
    std::vector<UID> meshUIDs;   // solo para modelos
    switch (type) {
    case Resource::Type::Texture:
        ok = ResourceTexture::ImportToLibrary(ToAbsolute(assetPath), resource->GetLibraryFile());
        break;
    case Resource::Type::Model:
        ok = ImportModel(assetPath, *resource, meshUIDs);
        break;
    default:
        break;
    }
    if (!ok) {
        if (isNew) resources.erase(resource->GetUID());   // no dejar un recurso a medias
        return 0;
    }
    // 5. Guardar el .meta junto al original
    SaveMeta(*resource, meshUIDs); 
    LOG("Importado '%s' -> UID %u", assetPath.c_str(), resource->GetUID());
    return resource->GetUID();
}


//  escanear assets/ al arrancar


bool ResourceManager::ReadMeta(const std::string& assetPath, MetaData& out) {
    std::ifstream in(ToAbsolute(MetaPath(assetPath)));
    if (!in) return false;                               // no tiene .meta
    const json j = json::parse(in, nullptr, false);
    if (j.is_discarded()) return false;                  // .meta roto

    out.uid = j.value("uid", 0u);
    out.type = TypeFromString(j.value("type", std::string()));
    out.modified = j.value("modified", 0LL);
    out.meshes.clear();
    if (j.contains("meshes") && j["meshes"].is_array()) {
        for (const json& v : j["meshes"]) out.meshes.push_back(v.is_number_unsigned() ? v.get<UID>() : 0);
    }
    return out.uid != 0;
}

bool ResourceManager::IsUpToDate(const std::string& assetPath, const MetaData& meta) {
    // 1. ¿Se ha modificado el original desde que se importó?
    if (meta.modified != FileTime(ToAbsolute(assetPath))) return false;

    // 2. ¿Siguen existiendo sus ficheros en Library/? (el suyo y, si es un modelo, sus mallas)
    std::error_code ec;
    if (!fs::exists(GenLibraryPath(meta.type, meta.uid), ec)) return false;
    for (UID mesh : meta.meshes) {
        if (mesh != 0 && !fs::exists(GenLibraryPath(Resource::Type::Mesh, mesh), ec)) return false;
    }
    return true;
}

void ResourceManager::RegisterFromMeta(const std::string& assetPath, const MetaData& meta) {
    if (GetResource(meta.uid)) return;                   // ya registrado

    // Se crea el recurso con su UID, pero NO se carga: se cargará cuando alguien lo pida
    Resource* resource = CreateNewResource(meta.type, meta.uid);
    if (!resource) return;
    resource->SetAssetsFile(assetPath);

    // Las submallas de un modelo también se registran (sus UIDs están en el .meta del modelo)
    for (UID mesh : meta.meshes) {
        if (mesh == 0 || GetResource(mesh)) continue;
        if (Resource* m = CreateNewResource(Resource::Type::Mesh, mesh)) m->SetAssetsFile(assetPath);
    }
}

UID ResourceManager::ImportOrRegister(const std::string& assetPath) {
    if (const UID uid = Find(assetPath)) return uid;     // ya está en el mapa (en esta sesión)

    MetaData meta;
    if (ReadMeta(assetPath, meta) && meta.type == TypeFromExtension(assetPath) && IsUpToDate(assetPath, meta)) {
        RegisterFromMeta(assetPath, meta);               // importado y al día: solo registrar
        return meta.uid;
    }
    return ImportFile(assetPath);                        // nuevo, modificado o falta en Library
}

void ResourceManager::ScanAssets() {
    const fs::path assetsDir = fs::path(GetBaseDir()) / "assets";
    std::error_code ec;
    if (!fs::is_directory(assetsDir, ec)) {
        LOG("Assets: no existe la carpeta '%s'", assetsDir.generic_string().c_str());
        return;
    }

    for (auto it = fs::recursive_directory_iterator(assetsDir, ec);
        !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::string relative = ToRelative(it->path().generic_string());
        if (TypeFromExtension(relative) == Resource::Type::Unknown) continue;   // .meta, shaders, .max...
        ImportOrRegister(relative);
    }
    LOG("Assets escaneados: %zu recursos registrados", resources.size());
}

// ?????????????????????????????????????????????
//  borrar assets
// ?????????????????????????????????????????????

std::vector<UID> ResourceManager::ResourcesOfAsset(const std::string& assetPath) const {
    std::vector<UID> uids;
    for (const auto& [uid, resource] : resources) {
        if (resource->GetAssetsFile() == assetPath) uids.push_back(uid);   // sin filtrar por tipo: tambien las submallas
    }
    return uids;
}

bool ResourceManager::IsAssetInUse(const std::string& assetPath) const {
    for (UID uid : ResourcesOfAsset(assetPath)) {
        if (resources.at(uid)->GetReferenceCount() > 0) return true;
    }
    return false;
}

bool ResourceManager::DeleteAsset(const std::string& assetPath) {
    if (IsAssetInUse(assetPath)) {
        LOG("No se puede borrar '%s': se esta usando en la escena", assetPath.c_str());
        return false;
    }

    std::error_code ec;
    // 1. Library: el fichero propio de cada recurso (.dds / .mesh / .model) y el recurso del mapa
    for (UID uid : ResourcesOfAsset(assetPath)) {
        fs::remove(resources[uid]->GetLibraryFile(), ec);
        resources.erase(uid);   // contador 0: nadie tiene un puntero a este recurso
    }
    // 2. El .meta y el fichero original de assets/
    fs::remove(ToAbsolute(MetaPath(assetPath)), ec);
    const bool removed = fs::remove(ToAbsolute(assetPath), ec);

    LOG("Asset borrado: '%s' (%s)", assetPath.c_str(), removed ? "ok" : "no se encontro el fichero");
    return removed;
}

// ?????????????????????????????????????????????
//  importar ficheros de fuera
// ?????????????????????????????????????????????

// Copia un fichero de fuera a assets/ con el mismo nombre. Devuelve su ruta relativa ("assets/x.png").
// Si ya hay uno con ese nombre, no se copia: se usa el que hay.
std::string ResourceManager::CopyIntoAssets(const std::string& sourcePath) const {
    const std::string relative = "assets/" + fs::path(sourcePath).filename().generic_string();
    const std::string dest = ToAbsolute(relative);
    std::error_code ec;
    if (fs::exists(dest, ec)) {
        LOG("'%s' ya existe en assets/: se usa el que hay", relative.c_str());
        return relative;
    }
    fs::copy_file(sourcePath, dest, ec);
    if (ec) {
        LOG("No se ha podido copiar '%s' a assets/: %s", sourcePath.c_str(), ec.message().c_str());
        return "";
    }
    LOG("Copiado a assets: %s", relative.c_str());
    return relative;
}

std::string ResourceManager::ImportExternalFile(const std::string& sourcePath) {
    const Resource::Type type = TypeFromExtension(sourcePath);
    if (type == Resource::Type::Unknown) {
        LOG("Importar: tipo de fichero no soportado '%s'", sourcePath.c_str());
        return "";
    }

    std::string relative = ToRelative(sourcePath);
    if (relative.rfind("assets/", 0) != 0) {          // no empieza por "assets/": está fuera -> copiar
        // Un modelo copia antes sus texturas, para que al importarlo las encuentre a su lado
        if (type == Resource::Type::Model) {
            for (const std::string& texture : FindModelTextures(sourcePath)) CopyIntoAssets(texture);
        }
        relative = CopyIntoAssets(sourcePath);
        if (relative.empty()) return "";
    }

    // Ya está en assets/: se importa (o solo se registra si ya estaba importado y al día)
    if (ImportOrRegister(relative) == 0) return "";
    return relative;
}