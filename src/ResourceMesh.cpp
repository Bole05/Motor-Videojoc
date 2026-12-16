#include "ResourceMesh.h"
#include <glad/glad.h>
#include <cfloat>
#include <fstream>
#include <cstring>
#include <cstdint>
#include "Log.h"

namespace {

    // Cabecera del fichero .mesh. Se escribe tal cual (como bytes) al principio del fichero.
    struct MeshHeader {
        char     magic[4];       // "MESH": para comprobar que el fichero es nuestro
        uint32_t version;
        uint32_t numVertices;
        uint32_t numIndices;
        uint32_t hasNormals;     // 0 o 1
        uint32_t hasTexCoords;   // 0 o 1
        float    aabbMin[3];
        float    aabbMax[3];
    };
    constexpr uint32_t MESH_VERSION = 1;

    // Escribe un vector entero como bytes
    template <typename T>
    void WriteArray(std::ofstream& out, const std::vector<T>& v) {
        if (!v.empty())
            out.write(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(T));
    }

    // Lee 'count' elementos en un vector (le da el tama?o justo y lo rellena de golpe)
    template <typename T>
    bool ReadArray(std::ifstream& in, std::vector<T>& v, size_t count) {
        v.resize(count);
        if (count == 0) return true;
        in.read(reinterpret_cast<char*>(v.data()), count * sizeof(T));
        return static_cast<bool>(in);
    }

} // namespace

bool ResourceMesh::SaveToFile(const std::string& path) const {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        LOG("ResourceMesh %u: no se puede escribir '%s'", uid, path.c_str());
        return false;
    }

    MeshHeader h{};
    std::memcpy(h.magic, "MESH", 4);
    h.version = MESH_VERSION;
    h.numVertices = GetVertexCount();
    h.numIndices = GetIndexCount();
    h.hasNormals = HasNormals() ? 1 : 0;
    h.hasTexCoords = HasTexCoords() ? 1 : 0;
    for (int i = 0; i < 3; ++i) {
        h.aabbMin[i] = aabbMin[i];
        h.aabbMax[i] = aabbMax[i];
    }

    out.write(reinterpret_cast<const char*>(&h), sizeof(h));   // 1. cabecera
    WriteArray(out, vertices);                                 // 2. datos
    WriteArray(out, normals);
    WriteArray(out, texCoords);
    WriteArray(out, indices);
    return static_cast<bool>(out);
}

bool ResourceMesh::LoadFromFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        LOG("ResourceMesh %u: no se encuentra '%s'", uid, path.c_str());
        return false;
    }

    // 1. Cabecera: ?es un .mesh nuestro y de esta versi¨®n?
    MeshHeader h{};
    in.read(reinterpret_cast<char*>(&h), sizeof(h));
    if (!in || std::memcmp(h.magic, "MESH", 4) != 0 || h.version != MESH_VERSION) {
        LOG("ResourceMesh %u: '%s' no es un fichero .mesh valido", uid, path.c_str());
        return false;
    }

    // 2. Datos: la cabecera dice cu¨¢ntos hay de cada cosa
    const size_t nv = h.numVertices;
    const bool ok = ReadArray(in, vertices, nv * 3)
        && ReadArray(in, normals, h.hasNormals ? nv * 3 : 0)
        && ReadArray(in, texCoords, h.hasTexCoords ? nv * 2 : 0)
        && ReadArray(in, indices, h.numIndices);
    if (!ok) {
        LOG("ResourceMesh %u: el fichero '%s' esta incompleto", uid, path.c_str());
        vertices.clear(); normals.clear(); texCoords.clear(); indices.clear();
        return false;
    }

    aabbMin = glm::vec3(h.aabbMin[0], h.aabbMin[1], h.aabbMin[2]);
    aabbMax = glm::vec3(h.aabbMax[0], h.aabbMax[1], h.aabbMax[2]);
    return true;
}

ResourceMesh::~ResourceMesh() {
    FreeGPU();
}

void ResourceMesh::ComputeAABB() {
    if (vertices.empty()) {
        aabbMin = aabbMax = glm::vec3(0.0f);
        return;
    }
    aabbMin = glm::vec3(FLT_MAX);
    aabbMax = glm::vec3(-FLT_MAX);
    for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
        const glm::vec3 v(vertices[i], vertices[i + 1], vertices[i + 2]);
        aabbMin = glm::min(aabbMin, v);
        aabbMax = glm::max(aabbMax, v);
    }
}

bool ResourceMesh::LoadInMemory() {
    // Si los datos no est¨¢n en RAM, se leen del .mesh de Library/
    if (vertices.empty() && !LoadFromFile(libraryFile)) return false;
    return UploadToGPU();
}

void ResourceMesh::UnloadFromMemory() {
    FreeGPU();
    // Se libera tambi¨¦n la RAM. Desde la fase 3 se volver¨¢ a leer del .mesh al necesitarla.
    vertices.clear();   vertices.shrink_to_fit();
    normals.clear();    normals.shrink_to_fit();
    texCoords.clear();  texCoords.shrink_to_fit();
    indices.clear();    indices.shrink_to_fit();
}

// Crea un buffer de OpenGL y le copia los datos
static unsigned int CreateBuffer(GLenum target, const void* data, size_t bytes) {
    GLuint id = 0;
    glGenBuffers(1, &id);
    glBindBuffer(target, id);
    glBufferData(target, static_cast<GLsizeiptr>(bytes), data, GL_STATIC_DRAW);
    glBindBuffer(target, 0);
    return id;
}

bool ResourceMesh::UploadToGPU() {
    FreeGPU();   // por si ya estaba subida

    vboVertices = CreateBuffer(GL_ARRAY_BUFFER, vertices.data(), vertices.size() * sizeof(float));
    if (HasNormals())
        vboNormals = CreateBuffer(GL_ARRAY_BUFFER, normals.data(), normals.size() * sizeof(float));
    if (HasTexCoords())
        vboTexCoords = CreateBuffer(GL_ARRAY_BUFFER, texCoords.data(), texCoords.size() * sizeof(float));
    ebo = CreateBuffer(GL_ELEMENT_ARRAY_BUFFER, indices.data(), indices.size() * sizeof(unsigned int));

    return vboVertices != 0 && ebo != 0;
}

void ResourceMesh::FreeGPU() {
    unsigned int* buffers[] = { &vboVertices, &vboNormals, &vboTexCoords, &ebo };
    for (unsigned int* id : buffers) {
        if (*id != 0) {
            glDeleteBuffers(1, id);
            *id = 0;
        }
    }
}