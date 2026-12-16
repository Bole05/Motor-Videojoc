#pragma once

#include <vector>
#include <glm/glm.hpp>
#include <string>
#include "Resource.h"

// Recurso malla: UNA submalla ya convertida (Library/Meshes/<uid>.mesh)
class ResourceMesh : public Resource {
public:
    explicit ResourceMesh(UID uid) : Resource(uid, Type::Mesh) {}
    ~ResourceMesh() override;

    // --- Datos en RAM (lo que se guarda en el fichero .mesh) ---
    std::vector<float> vertices;        // x, y, z por v¨¦rtice
    std::vector<float> normals;         // x, y, z por v¨¦rtice (vac¨ªo si no tiene)
    std::vector<float> texCoords;       // u, v por v¨¦rtice (vac¨ªo si no tiene)
    std::vector<unsigned int> indices;  // 3 por tri¨¢ngulo

    glm::vec3 aabbMin = glm::vec3(0.0f);
    glm::vec3 aabbMax = glm::vec3(0.0f);

    unsigned int GetVertexCount() const { return static_cast<unsigned int>(vertices.size() / 3); }
    unsigned int GetIndexCount() const { return static_cast<unsigned int>(indices.size()); }
    bool HasNormals() const { return !normals.empty(); }
    bool HasTexCoords() const { return !texCoords.empty(); }

    // calcula aabbMin / aabbMax a partir de los v¨¦rtices
    void ComputeAABB();  

    // Formato propio: fichero binario .mesh
    bool SaveToFile(const std::string& path) const;
    bool LoadFromFile(const std::string& path);

    // --- Buffers en la GPU (0 = no subido) ---
    unsigned int vboVertices = 0;
    unsigned int vboNormals = 0;
    unsigned int vboTexCoords = 0;
    unsigned int ebo = 0;               // buffer de ¨ªndices

protected:
    bool LoadInMemory() override;
    void UnloadFromMemory() override;

private:
    bool UploadToGPU();
    void FreeGPU();
};