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

// Opciones de importado de un modelo (se guardan en el .meta)
struct ModelImportOptions {
    float globalScale = 1.0f;
    int upAxis = 0;              // 0 = Y arriba (sin cambios), 1 = Z arriba -> Y arriba
    bool ignoreCameras = false;
    bool ignoreLights = false;
};

// Jerarquia de un modelo importado (Library/Models/<uid>.model, JSON)
class ResourceModel : public Resource {
public:
    explicit ResourceModel(UID uid) : Resource(uid, Type::Model) {}

    ModelNodeData root;
    glm::vec3 center = glm::vec3(0.0f);   // Para centrar y escalar el modelo
    float radius = 1.0f;
    float scale = 1.0f;                   // escala global con la que se importo

    ModelImportOptions options;

    bool SaveToFile(const std::string& path) const;
    bool LoadFromFile(const std::string& path);

protected:
    bool LoadInMemory() override { return LoadFromFile(libraryFile); }
    void UnloadFromMemory() override { root = ModelNodeData(); }
};