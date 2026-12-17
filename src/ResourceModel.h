#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "Resource.h"

// Una submalla de un nodo y la textura de su material
struct ModelMeshRef {
    UID mesh = 0;      // ResourceMesh
    UID texture = 0;   // ResourceTexture (0 = sin textura)
};

// Un nodo de la jerarquía del modelo (luego será un GameObject)
struct ModelNodeData {
    std::string name;
    glm::mat4 transform = glm::mat4(1.0f);   // transform local respecto al padre
    std::vector<ModelMeshRef> meshes;        // submallas que dibuja este nodo
    std::vector<ModelNodeData> children;
};

// Recurso modelo: la jerarquía de un FBX ya importado (Library/Models/<uid>.model, en JSON).
// No contiene vértices ni píxeles: solo los UIDs de sus mallas y texturas.
class ResourceModel : public Resource {
public:
    explicit ResourceModel(UID uid) : Resource(uid, Type::Model) {}

    ModelNodeData root;
    glm::vec3 center = glm::vec3(0.0f);   // centro y radio del modelo entero,
    float radius = 1.0f;                  // para centrarlo y escalarlo al ponerlo en la escena

    bool SaveToFile(const std::string& path) const;
    bool LoadFromFile(const std::string& path);

protected:
    bool LoadInMemory() override { return LoadFromFile(libraryFile); }
    void UnloadFromMemory() override { root = ModelNodeData(); }
};