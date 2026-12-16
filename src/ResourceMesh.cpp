#include "ResourceMesh.h"
#include <glad/glad.h>
#include <cfloat>
#include "Log.h"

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
    // Fase 3: aqu¨ª se leer¨¢ el fichero .mesh de Library/ si los datos no est¨¢n en RAM.
    // De momento solo funciona si alguien ha rellenado los vectores antes.
    if (vertices.empty() || indices.empty()) {
        LOG("ResourceMesh %u: no hay datos que subir a la GPU", uid);
        return false;
    }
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