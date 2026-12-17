#pragma once

#include <vector>
#include <glm/glm.hpp>
#include <string>
#include "Resource.h"

// Una submalla en formato propio (Library/Meshes/<uid>.mesh)
class ResourceMesh : public Resource {
public:
    explicit ResourceMesh(UID uid) : Resource(uid, Type::Mesh) {}
    ~ResourceMesh() override;

    // Datos en RAM
    std::vector<float> vertices;
    std::vector<float> normals;
    std::vector<float> texCoords;
    std::vector<unsigned int> indices;

    glm::vec3 aabbMin = glm::vec3(0.0f);
    glm::vec3 aabbMax = glm::vec3(0.0f);

    unsigned int GetVertexCount() const { return static_cast<unsigned int>(vertices.size() / 3); }
    unsigned int GetIndexCount() const { return static_cast<unsigned int>(indices.size()); }
    bool HasNormals() const { return !normals.empty(); }
    bool HasTexCoords() const { return !texCoords.empty(); }

    void ComputeAABB();  

    // Formato propio binario
    bool SaveToFile(const std::string& path) const;
    bool LoadFromFile(const std::string& path);

    // Buffers en GPU (0 = sin subir)
    unsigned int vboVertices = 0;
    unsigned int vboNormals = 0;
    unsigned int vboTexCoords = 0;
    unsigned int ebo = 0;

protected:
    bool LoadInMemory() override;
    void UnloadFromMemory() override;

private:
    bool UploadToGPU();
    void FreeGPU();
};