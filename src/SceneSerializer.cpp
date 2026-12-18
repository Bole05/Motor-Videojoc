#include "SceneSerializer.h"
#include "GameObject.h"
#include "ComponentTransform.h"
#include "ComponentMesh.h"
#include "ComponentTexture.h"
#include "ComponentCamera.h"
#include "Geometria.h"
#include "Texture.h"
#include "ResourceModel.h"
#include "Log.h"
#include <unordered_map>
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <filesystem>
#include <fstream>

//Renombrar
//Para renombrar una variable de tipo tipo
using json = nlohmann::json;
//Para renombrar funcion
namespace fs = std::filesystem;
using SceneList = SceneSerializer::SceneList;

namespace {   // funciones internas de este .cpp = esconder que otra class no la puede ver

    //json no se entiende un glm::vec3, solo numero,texto,booleanos, array y objetos, por lo tanto debemos hacer un paso más en inicio para convertir tip vec en forma de que el json que la puede entender 
    json Vec3ToJson(const glm::vec3& v) {
        return json::array({ v.x, v.y, v.z });
    }

    //Leer y contiviertir en Vec3
    glm::vec3 ReadVec3(const json& j, const char* key, const glm::vec3& def) {
        const auto it = j.find(key);
        if (it == j.end() || !it->is_array() || it->size() != 3) return def;
        return glm::vec3((*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>());
    }

    // Ruta absoluta -> relativa a la carpeta del ejecutable
    std::string MakeRelativePath(const std::string& path) {
        if (path.empty() || path.rfind("(primitiva)", 0) == 0) return path;

        fs::path p = fs::path(path).lexically_normal();
        if (const char* base = SDL_GetBasePath()) {
            const fs::path baseDir = fs::path(base).lexically_normal().parent_path();
            const fs::path rel = p.lexically_relative(baseDir);
            if (!rel.empty() && *rel.begin() != "..") return rel.generic_string();
        }
        return p.generic_string();

    }

    // Ruta relativa -> absoluta (carpeta de trabajo o junto al .exe)
    std::string ResolvePath(const std::string& path) {
        std::error_code ec;
        if (fs::exists(path, ec)) return path;
        if (const char* base = SDL_GetBasePath()) {
            const std::string candidate = std::string(base) + path;
            if (fs::exists(candidate, ec)) return candidate;
        }
        return "";
    }

    //convertir una matrix de 4x4 en forma array, para que la libreria se entienda
    json Mat4ToJson(const glm::mat4& m) {
        const float* p = glm::value_ptr(m);
        return json(std::vector<float>(p, p + 16));
    }

    //Convertir la forma que se entienda en Mat4x4
    glm::mat4 ReadMat4(const json& j, const char* key) {
        glm::mat4 m(1.0f);
        const auto it = j.find(key);
        if (it == j.end() || !it->is_array() || it->size() != 16) return m;
        float* p = glm::value_ptr(m);
        for (size_t i = 0; i < 16; ++i) p[i] = (*it)[i].get<float>();
        return m;
    }

    //Lo que hace este bloque es coger un GameObject y convertirlo en objecto Json
    json GameObjectToJson(const GameObject& obj) {//ller el Gameobject
        json j;
        j["uid"] = obj.uid;
        j["name"] = obj.name;
        j["visible"] = obj.visible;

        // Transform
        json t;
        t["position"] = Vec3ToJson(obj.transform->position);
        t["rotation"] = Vec3ToJson(obj.transform->rotation);
        t["scale"] = Vec3ToJson(obj.transform->scale);
        t["baseTransform"] = Mat4ToJson(obj.transform->baseTransform);
        j["transform"] = t;

        // Mesh (opcional): de donde sale, no los vertices
        if (const ComponentMesh* mesh = obj.GetComponent<ComponentMesh>()) {
            json m;
            if (!mesh->resourceRefs.empty()) {
                // Recursos: UIDs de malla y textura
                json refs = json::array();
                for (const ModelMeshRef& ref : mesh->resourceRefs) {
                    json r;
                    r["mesh"] = ref.mesh;
                    r["texture"] = ref.texture;
                    refs.push_back(r);
                }
                m["resources"] = refs;
            }
            else {
                m["source"] = mesh->geometry ? MakeRelativePath(mesh->geometry->GetFilePath()) : "";
                m["meshIndices"] = mesh->meshIndices;
            }
            m["color"] = Vec3ToJson(mesh->color);
            m["wireframe"] = mesh->wireframe;
            j["mesh"] = m;
        }

        // Textura (opcional)
        if (const ComponentTexture* texture = obj.GetComponent<ComponentTexture>()) {
            json tx;
            tx["showTexture"] = texture->showTexture;
            tx["overrideTexture"] = texture->HasOverride() ? MakeRelativePath(texture->overrideTexture->GetPath()) : "";
            tx["useCheckerTexture"] = texture->useCheckerTexture;
            j["texture"] = tx;
        }

        // Camara (opcional)
        if (const ComponentCamera* camera = obj.GetComponent<ComponentCamera>()) {
            json c;
            c["fov"] = camera->fov;
            c["near"] = camera->nearPlane;
            c["far"] = camera->farPlane;
            c["culling"] = camera->frustumCulling;
            j["camera"] = c;
        }

        // Hijos
        json children = json::array();
        for (const auto& child : obj.children) {
            children.push_back(GameObjectToJson(*child));
        }
        j["children"] = children;
        return j;
    }

    std::shared_ptr<Geometria> GetGeometry(const std::string& source, SceneResourceCache& cache) {
        if (auto it = cache.geometries.find(source); it != cache.geometries.end()) return it->second;

        auto geom = std::make_shared<Geometria>();
        bool ok = false;

        const std::string prefix = "(primitiva) ";
        if (source.rfind(prefix, 0) == 0) {
            // Primitiva: por su nombre
            const std::string name = source.substr(prefix.size());
            const PrimitiveType types[] = { PrimitiveType::Cube, PrimitiveType::Sphere, PrimitiveType::Cylinder,
                                            PrimitiveType::Cone, PrimitiveType::Plane, PrimitiveType::Pyramid };
            for (PrimitiveType t : types) {
                if (name == Geometria::PrimitiveName(t)) { ok = geom->CreatePrimitive(t); break; }
            }
        }
        else {
            const std::string disk = ResolvePath(source);
            ok = !disk.empty() && geom->Load(disk);
        }

        if (!ok) {
            LOG("Escena: no se ha podido cargar la malla '%s'", source.c_str());
            return nullptr;
        }
        cache.geometries[source] = geom;
        return geom;
    }

    std::shared_ptr<Texture> GetTexture(const std::string& path, SceneResourceCache& cache) {
        if (auto it = cache.textures.find(path); it != cache.textures.end()) return it->second;

        auto tex = std::make_shared<Texture>();
        const std::string disk = ResolvePath(path);
        if (disk.empty() || !tex->Load(disk)) {
            LOG("Escena: no se ha podido cargar la textura '%s'", path.c_str());
            return nullptr;
        }
        cache.textures[path] = tex;
        return tex;
    }

    std::shared_ptr<GameObject> GameObjectFromJson(const json& j, GameObject* parent, SceneResourceCache& cache) {
        auto obj = std::make_shared<GameObject>(j.value("name", std::string("GameObject")), parent);
        obj->uid = j.value("uid", obj->uid);
        obj->visible = j.value("visible", true);

        // Transform
        if (j.contains("transform")) {
            const json& t = j["transform"];
            obj->transform->position = ReadVec3(t, "position", glm::vec3(0.0f));
            obj->transform->rotation = ReadVec3(t, "rotation", glm::vec3(0.0f));
            obj->transform->scale = ReadVec3(t, "scale", glm::vec3(1.0f));
            obj->transform->baseTransform = ReadMat4(t, "baseTransform");
        }

        // Mesh
        if (j.contains("mesh")) {
            const json& m = j["mesh"];
            auto* mesh = static_cast<ComponentMesh*>(obj->CreateComponent(ComponentType::MESH));
            mesh->color = ReadVec3(m, "color", glm::vec3(0.75f));
            mesh->wireframe = m.value("wireframe", false);

            const std::string source = m.value("source", std::string());
            if (m.contains("resources") && m["resources"].is_array() && !m["resources"].empty()) {
                // Recursos por UID
                std::vector<ModelMeshRef> refs;
                for (const auto& r : m["resources"]) refs.push_back({ r.value("mesh", 0u), r.value("texture", 0u) });
                mesh->SetMeshResources(refs);
            }
            else if (!source.empty()) {
                mesh->geometry = GetGeometry(source, cache);
                if (mesh->geometry && m.contains("meshIndices")) {
                    for (const auto& idx : m["meshIndices"]) {
                        const unsigned int i = idx.get<unsigned int>();
                        if (i < mesh->geometry->GetMeshCount()) mesh->meshIndices.push_back(i);
                    }
                }
            }
        }

        // Cámara
        if (j.contains("camera")) {
            const json& c = j["camera"];
            auto* camera = static_cast<ComponentCamera*>(obj->CreateComponent(ComponentType::CAMERA));
            camera->fov = c.value("fov", 60.0f);
            camera->nearPlane = c.value("near", 0.1f);
            camera->farPlane = c.value("far", 100.0f);
            camera->frustumCulling = c.value("culling", true);
        }

        // Textura
        if (j.contains("texture")) {
            const json& tx = j["texture"];
            auto* texture = static_cast<ComponentTexture*>(obj->CreateComponent(ComponentType::TEXTURE));
            texture->showTexture = tx.value("showTexture", true);
            texture->useCheckerTexture = tx.value("useCheckerTexture", false);
            const std::string texPath = tx.value("overrideTexture", std::string());
            if (!texPath.empty()) texture->overrideTexture = GetTexture(texPath, cache);
        }

        // Hijos
        if (j.contains("children")) {
            for (const auto& child : j["children"]) {
                obj->children.push_back(GameObjectFromJson(child, obj.get(), cache));
            }
        }
        return obj;
    }

    json SceneToJson(const SceneList& scene) {
        json root;
        root["version"] = 1;
        json objects = json::array();
        for (const auto& obj : scene) objects.push_back(GameObjectToJson(*obj));
        root["gameObjects"] = objects;
        return root;
    }

    bool SceneFromJson(const json& root, SceneList& outScene, SceneResourceCache& cache) {
        if (!root.is_object() || !root.contains("gameObjects")) return false;
        try {
            SceneList loaded;
            for (const auto& j : root["gameObjects"]) {
                loaded.push_back(GameObjectFromJson(j, nullptr, cache));
            }
            outScene = std::move(loaded);
            return true;
        }
        catch (const json::exception& e) {
            LOG("Escena: error al leer los datos (%s)", e.what());
            return false;
        }
    }

 }

// Guardar Modificación
bool SceneSerializer::SaveToFile(const std::string& path, const SceneList& scene) {

    //Crear una carpeta especifica para uso de guardar las diferentes verciones 
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);

    //Abrir el fichero
    std::ofstream file(path);
    if (!file) {
        LOG("No se puede escribir la escena en %s", path.c_str());
        return false;
    }

    //Guardamos una nueva verción
    file << SceneToJson(scene).dump(2, ' ', false, json::error_handler_t::replace);
    LOG("Escena guardada en %s", path.c_str());
    return true;
}

bool SceneSerializer::LoadFromFile(const std::string& path, SceneList& outScene, SceneResourceCache& cache) {
    std::ifstream file(path);
    if (!file) {
        LOG("Escena: no se encuentra el fichero %s", path.c_str());
        return false;
    }

    const json root = json::parse(file, nullptr, false);
    if (root.is_discarded() || !SceneFromJson(root, outScene, cache)) {
        LOG("Escena: %s no es un fichero de escena valido", path.c_str());
        return false;
    }
    LOG("Escena cargada desde %s", path.c_str());
    return true;
}

std::shared_ptr<GameObject> SceneSerializer::FindByUID(const SceneList& scene, uint32_t uid) {
    if (uid == 0) return nullptr;
    for (const auto& obj : scene) {
        if (obj->uid == uid) return obj;
        if (auto found = FindByUID(obj->children, uid))
            return found;
    }
    return nullptr;
}

std::string SceneSerializer::ToString(const SceneList& scene) {
    return SceneToJson(scene).dump(-1, ' ',false,json::error_handler_t::replace);
}

bool SceneSerializer::FromString(const std::string& text, SceneList& outScene, SceneResourceCache& cache) {
    const json root = json::parse(text, nullptr, false);
    if (root.is_discarded()) return false;
    return SceneFromJson(root, outScene, cache);
}

void SceneSerializer::CollectResources(const SceneList& scene, SceneResourceCache& cache) {
    for (const auto& obj : scene) {
        const ComponentMesh* mesh = obj->GetComponent<ComponentMesh>();
        if (mesh && mesh->geometry && !mesh->geometry->IsFromResources()) {
            cache.geometries.emplace(MakeRelativePath(mesh->geometry->GetFilePath()), mesh->geometry);
        }
        const ComponentTexture* texture = obj->GetComponent<ComponentTexture>();
        if (texture && texture->HasOverride()) {
            cache.textures.emplace(MakeRelativePath(texture->overrideTexture->GetPath()), texture->overrideTexture);
        }
        CollectResources(obj->children, cache);
    }
}