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

    json TextureOptionsToJson(const TextureImportOptions& o) {
        return { {"filter", o.filter}, {"wrap", o.wrap}, {"flipX", o.flipX}, {"flipY", o.flipY} };
    }

    void TextureOptionsFromJson(const json& j, TextureImportOptions& o) {
        o.filter = j.value("filter", o.filter);
        o.wrap = j.value("wrap", o.wrap);
        o.flipX = j.value("flipX", o.flipX);
        o.flipY = j.value("flipY", o.flipY);
    }

    json ModelOptionsToJson(const ModelImportOptions& o) {
        return { {"globalScale", o.globalScale}, {"upAxis", o.upAxis},
                 {"ignoreCameras", o.ignoreCameras}, {"ignoreLights", o.ignoreLights} };
    }

    void ModelOptionsFromJson(const json& j, ModelImportOptions& o) {
        o.globalScale = j.value("globalScale", o.globalScale);
        o.upAxis = j.value("upAxis", o.upAxis);
        o.ignoreCameras = j.value("ignoreCameras", o.ignoreCameras);
        o.ignoreLights = j.value("ignoreLights", o.ignoreLights);
    }

    // Fecha de modificacion de un fichero
    long long FileTime(const std::string& absPath) {
        std::error_code ec;
        const auto t = fs::last_write_time(absPath, ec);
        return ec ? 0 : static_cast<long long>(t.time_since_epoch().count());
    }

}

std::string ResourceManager::GetBaseDir() {
    const char* base = SDL_GetBasePath();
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
    do { uid = dist(generator); } while (resources.count(uid) > 0);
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

    Resource* ptr = resource.get();
    resources[uid] = std::move(resource);
    ptr->SetLibraryFile(GenLibraryPath(type, uid));
    return ptr;
}

Resource* ResourceManager::RequestResource(UID uid) {
    auto it = resources.find(uid);
    if (it == resources.end()) return nullptr;
    if (!it->second->LoadToMemory()) return nullptr;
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
    std::string ext = fs::path(path).extension().string();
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
    if (fs::path(relativePath).is_absolute()) return relativePath;
    return GetBaseDir() + relativePath;
}

std::string ResourceManager::ToRelative(const std::string& absolutePath) {
    const fs::path base = fs::path(GetBaseDir()).lexically_normal().parent_path();
    const fs::path rel = fs::path(absolutePath).lexically_normal().lexically_relative(base);
    if (rel.empty() || *rel.begin() == "..") return fs::path(absolutePath).generic_string();
    return rel.generic_string();
}

bool ResourceManager::SaveMeta(const Resource& resource, const std::vector<UID>& meshUIDs) const {
    json j;
    j["uid"] = resource.GetUID();
    j["type"] = TypeToString(resource.GetType());
    j["modified"] = FileTime(ToAbsolute(resource.GetAssetsFile()));
    if (!meshUIDs.empty()) j["meshes"] = meshUIDs;
    if (resource.GetType() == Resource::Type::Texture)
        j["options"] = TextureOptionsToJson(static_cast<const ResourceTexture&>(resource).options);
    else if (resource.GetType() == Resource::Type::Model)
        j["options"] = ModelOptionsToJson(static_cast<const ResourceModel&>(resource).options);

    const std::string metaFile = ToAbsolute(MetaPath(resource.GetAssetsFile()));
    std::ofstream out(metaFile);
    if (!out) {
        LOG("Meta: no se puede escribir '%s'", metaFile.c_str());
        return false;
    }
    out << j.dump(2);
    return true;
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
        // Solo el recurso principal (las submallas comparten fichero)
        if (resource->GetAssetsFile() == assetPath && resource->GetType() == TypeFromExtension(assetPath)) return uid;
    }
    return 0;
}

UID ResourceManager::ImportFile(const std::string& assetPath) {
    const Resource::Type type = TypeFromExtension(assetPath);
    if (type == Resource::Type::Unknown) {
        LOG("Importar: tipo de fichero no soportado '%s'", assetPath.c_str());
        return 0;
    }

    // UID y opciones: en memoria o en su .meta
    MetaData meta;
    const bool hasMeta = ReadMeta(assetPath, meta) && meta.type == type;
    UID uid = Find(assetPath);
    if (uid == 0 && hasMeta) uid = meta.uid;

    Resource* resource = GetResource(uid);
    const bool isNew = (resource == nullptr);
    if (isNew) resource = CreateNewResource(type, uid);
    if (!resource) return 0;
    resource->SetAssetsFile(assetPath);
    if (isNew && hasMeta) ApplyMetaOptions(*resource, meta);

    // Convertir al formato de Library
    bool ok = false;
    std::vector<UID> meshUIDs;
    switch (type) {
    case Resource::Type::Texture: {
        ResourceTexture& texture = static_cast<ResourceTexture&>(*resource);
        ok = ResourceTexture::ImportToLibrary(ToAbsolute(assetPath), texture.GetLibraryFile(), texture.options);
        if (ok) ok = texture.Reload();   // si ya se estaba usando, se ve el cambio al momento
        break;
    }
    case Resource::Type::Model:
        ok = ImportModel(assetPath, *resource, meshUIDs);
        break;
    default:
        break;
    }
    if (!ok) {
        if (isNew) resources.erase(resource->GetUID());
        return 0;
    }
    SaveMeta(*resource, meshUIDs); 
    LOG("Importado '%s' -> UID %u", assetPath.c_str(), resource->GetUID());
    return resource->GetUID();
}

bool ResourceManager::ReadMeta(const std::string& assetPath, MetaData& out) {
    std::ifstream in(ToAbsolute(MetaPath(assetPath)));
    if (!in) return false;
    const json j = json::parse(in, nullptr, false);
    if (j.is_discarded()) return false;

    out.uid = j.value("uid", 0u);
    out.type = TypeFromString(j.value("type", std::string()));
    out.modified = j.value("modified", 0LL);
    out.meshes.clear();
    if (j.contains("meshes") && j["meshes"].is_array()) {
        for (const json& v : j["meshes"]) out.meshes.push_back(v.is_number_unsigned() ? v.get<UID>() : 0);
    }
    out.textureOptions = TextureImportOptions();
    out.modelOptions = ModelImportOptions();
    if (j.contains("options") && j["options"].is_object()) {
        if (out.type == Resource::Type::Texture) TextureOptionsFromJson(j["options"], out.textureOptions);
        if (out.type == Resource::Type::Model) ModelOptionsFromJson(j["options"], out.modelOptions);
    }
    return out.uid != 0;
}

void ResourceManager::ApplyMetaOptions(Resource& resource, const MetaData& meta) {
    if (resource.GetType() == Resource::Type::Texture)
        static_cast<ResourceTexture&>(resource).options = meta.textureOptions;
    else if (resource.GetType() == Resource::Type::Model)
        static_cast<ResourceModel&>(resource).options = meta.modelOptions;
}

bool ResourceManager::IsUpToDate(const std::string& assetPath, const MetaData& meta) {
    // Al dia si no ha cambiado y sus ficheros de Library existen
    if (meta.modified != FileTime(ToAbsolute(assetPath))) return false;

    std::error_code ec;
    if (!fs::exists(GenLibraryPath(meta.type, meta.uid), ec)) return false;
    for (UID mesh : meta.meshes) {
        if (mesh != 0 && !fs::exists(GenLibraryPath(Resource::Type::Mesh, mesh), ec)) return false;
    }
    return true;
}

void ResourceManager::RegisterFromMeta(const std::string& assetPath, const MetaData& meta) {
    if (GetResource(meta.uid)) return;

    // Registrar sin cargar (tambien las submallas)
    Resource* resource = CreateNewResource(meta.type, meta.uid);
    if (!resource) return;
    resource->SetAssetsFile(assetPath);
    ApplyMetaOptions(*resource, meta);

    for (UID mesh : meta.meshes) {
        if (mesh == 0 || GetResource(mesh)) continue;
        if (Resource* m = CreateNewResource(Resource::Type::Mesh, mesh)) m->SetAssetsFile(assetPath);
    }
}

UID ResourceManager::ImportOrRegister(const std::string& assetPath) {
    if (const UID uid = Find(assetPath)) return uid;

    MetaData meta;
    if (ReadMeta(assetPath, meta) && meta.type == TypeFromExtension(assetPath) && IsUpToDate(assetPath, meta)) {
        RegisterFromMeta(assetPath, meta);
        return meta.uid;
    }
    return ImportFile(assetPath);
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
        if (TypeFromExtension(relative) == Resource::Type::Unknown) continue;
        ImportOrRegister(relative);
    }
    LOG("Assets escaneados: %zu recursos registrados", resources.size());
}

// ---------------------------------------------
// Borrar assets
// ---------------------------------------------

std::vector<UID> ResourceManager::ResourcesOfAsset(const std::string& assetPath) const {
    std::vector<UID> uids;
    for (const auto& [uid, resource] : resources) {
        if (resource->GetAssetsFile() == assetPath) uids.push_back(uid);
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
    for (UID uid : ResourcesOfAsset(assetPath)) {
        fs::remove(resources[uid]->GetLibraryFile(), ec);
        resources.erase(uid);
    }
    fs::remove(ToAbsolute(MetaPath(assetPath)), ec);
    const bool removed = fs::remove(ToAbsolute(assetPath), ec);

    LOG("Asset borrado: '%s' (%s)", assetPath.c_str(), removed ? "ok" : "no se encontro el fichero");
    return removed;
}

// ---------------------------------------------
// Importar ficheros externos
// ---------------------------------------------

// Copia a assets/ con el mismo nombre (si ya existe, usa el que hay)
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
    if (relative.rfind("assets/", 0) != 0) {
        // Primero sus texturas, para que el importador las encuentre
        if (type == Resource::Type::Model) {
            for (const std::string& texture : FindModelTextures(sourcePath)) CopyIntoAssets(texture);
        }
        relative = CopyIntoAssets(sourcePath);
        if (relative.empty()) return "";
    }

    if (ImportOrRegister(relative) == 0) return "";
    return relative;
}