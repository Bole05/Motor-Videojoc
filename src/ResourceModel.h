#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "Resource.h"

// Submalla de un nodo y su textura
struct ModelMeshRef {
    UID mesh = 0;
    UID texture = 0;   // 0 = sin textura
};

// Nodo de la jerarquia del modelo
struct ModelNodeData {
    std::string name;
    glm::mat4 transform = glm::mat4(1.0f);
    std::vector<ModelMeshRef> meshes;
    std::vector<ModelNodeData> children;
};

// Jerarquia de un modelo importado (Library/Models/<uid>.model, JSON)
class ResourceModel : public Resource {
public:
    explicit ResourceModel(UID uid) : Resource(uid, Type::Model) {}

    ModelNodeData root;
    glm::vec3 center = glm::vec3(0.0f);   // Para centrar y escalar el modelo
    float radius = 1.0f;

    bool SaveToFile(const std::string& path) const;
    bool LoadFromFile(const std::string& path);

protected:
    bool LoadInMemory() override { return LoadFromFile(libraryFile); }
    void UnloadFromMemory() override { root = ModelNodeData(); }
};