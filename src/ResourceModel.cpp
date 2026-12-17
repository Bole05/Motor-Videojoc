#include "ResourceModel.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "Log.h"

using json = nlohmann::json;

namespace {

    // Nodo -> JSON (recursiva, como GameObjectToJson del serializador)
    json NodeToJson(const ModelNodeData& node) {
        json j;
        j["name"] = node.name;
        const float* m = glm::value_ptr(node.transform);
        j["transform"] = std::vector<float>(m, m + 16);

        json meshes = json::array();
        for (const ModelMeshRef& ref : node.meshes) {
            json r;
            r["mesh"] = ref.mesh;
            r["texture"] = ref.texture;
            meshes.push_back(r);
        }
        j["meshes"] = meshes;

        json children = json::array();
        for (const ModelNodeData& child : node.children) children.push_back(NodeToJson(child));
        j["children"] = children;
        return j;
    }

    // JSON -> Nodo (recursiva, como GameObjectFromJson)
    ModelNodeData NodeFromJson(const json& j) {
        ModelNodeData node;
        node.name = j.value("name", std::string("Nodo"));

        if (auto it = j.find("transform"); it != j.end() && it->is_array() && it->size() == 16) {
            float* m = glm::value_ptr(node.transform);
            for (size_t i = 0; i < 16; ++i) m[i] = (*it)[i].get<float>();
        }
        if (auto it = j.find("meshes"); it != j.end() && it->is_array()) {
            for (const json& r : *it) {
                node.meshes.push_back({ r.value("mesh", 0u), r.value("texture", 0u) });
            }
        }
        if (auto it = j.find("children"); it != j.end() && it->is_array()) {
            for (const json& child : *it) node.children.push_back(NodeFromJson(child));
        }
        return node;
    }

} // namespace

bool ResourceModel::SaveToFile(const std::string& path) const {
    json j;
    j["center"] = json::array({ center.x, center.y, center.z });
    j["radius"] = radius;
    j["root"] = NodeToJson(root);

    std::ofstream out(path);
    if (!out) {
        LOG("ResourceModel %u: no se puede escribir '%s'", uid, path.c_str());
        return false;
    }
    out << j.dump(2, ' ', false, json::error_handler_t::replace);
    return static_cast<bool>(out);
}

bool ResourceModel::LoadFromFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        LOG("ResourceModel %u: no se encuentra '%s'", uid, path.c_str());
        return false;
    }
    const json j = json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.contains("root")) {
        LOG("ResourceModel %u: '%s' no es un fichero .model valido", uid, path.c_str());
        return false;
    }

    try {
        root = NodeFromJson(j["root"]);
        if (auto it = j.find("center"); it != j.end() && it->is_array() && it->size() == 3) {
            center = glm::vec3((*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>());
        }
        radius = j.value("radius", 1.0f);
    }
    catch (const json::exception& e) {
        LOG("ResourceModel %u: error al leer '%s' (%s)", uid, path.c_str(), e.what());
        root = ModelNodeData();
        return false;
    }
    return true;
}