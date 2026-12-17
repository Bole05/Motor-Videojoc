#include "ResourceManager.h"
#include "ResourceMesh.h"
#include "ResourceModel.h"
#include "Log.h"

#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <map>

namespace fs = std::filesystem;

namespace {

    // Assimp guarda las matrices por filas y glm por columnas -> hay que trasponer
    glm::mat4 ToGlm(const aiMatrix4x4& m) {
        return glm::transpose(glm::make_mat4(&m.a1));
    }

    // Igual que en Geometria.cpp: los FBX de Blender traen en cada nodo una rotación de -90º en X
    // y escala 100, pero los vértices ya vienen en Y-arriba. Se quita para que no salga tumbado.
    glm::mat4 RemoveBlenderAxisCorrection(const glm::mat4& local) {
        glm::vec3 scale, translation, skew;
        glm::vec4 perspective;
        glm::quat rotation;
        if (!glm::decompose(local, scale, rotation, translation, skew, perspective)) return local;

        const glm::quat blenderRot = glm::angleAxis(glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        const bool isBlenderRot = std::abs(glm::dot(rotation, blenderRot)) > 0.9999f;
        const bool isScale100 = std::abs(scale.x - 100.0f) < 0.5f &&
            std::abs(scale.y - 100.0f) < 0.5f &&
            std::abs(scale.z - 100.0f) < 0.5f;
        if (!isBlenderRot || !isScale100) return local;
        return glm::translate(glm::mat4(1.0f), translation);
    }

    // Igual que en Geometria.cpp: busca la imagen de un material en varias carpetas razonables.
    // Devuelve la ruta ABSOLUTA, o "" si no la encuentra.
    std::string ResolveTexturePath(const std::string& texPath, const std::string& modelPath) {
        std::string normalized = texPath;
        std::replace(normalized.begin(), normalized.end(), '\\', '/');

        const fs::path modelDir = fs::path(modelPath).parent_path();
        const fs::path original(normalized);
        const fs::path fileName = original.filename();

        const fs::path candidates[] = {
            original,
            modelDir / original,
            modelDir / fileName,
            modelDir / "textures" / fileName,
            modelDir / "Textures" / fileName,
            modelDir.parent_path() / "textures" / fileName,
            modelDir.parent_path() / fileName,
        };
        for (const fs::path& c : candidates) {
            std::error_code ec;
            if (!c.empty() && fs::is_regular_file(c, ec)) return fs::absolute(c, ec).generic_string();
        }
        return "";
    }

    // Datos de cada aiMesh que necesita BuildNode
    struct ImportedMesh {
        UID mesh = 0;                        // 0 = submalla descartada
        UID texture = 0;                     // textura de su material
        glm::vec3 aabbMin = glm::vec3(0.0f);
        glm::vec3 aabbMax = glm::vec3(0.0f);
    };

    // Copia un aiNode (y sus hijos) a ModelNodeData. Igual que Geometria::BuildNode,
    // pero guardando UIDs en lugar de índices. Va calculando también la caja del modelo entero.
    void BuildNode(const aiNode* node, const glm::mat4& pendingLocal, const glm::mat4& parentGlobal,
        const std::vector<ImportedMesh>& meshes, ModelNodeData& out,
        glm::vec3& minV, glm::vec3& maxV) {
        const glm::mat4 local = RemoveBlenderAxisCorrection(pendingLocal * ToGlm(node->mTransformation));
        const glm::mat4 global = parentGlobal * local;

        out.name = node->mName.length > 0 ? node->mName.C_Str() : "Nodo";
        out.transform = local;

        for (unsigned int i = 0; i < node->mNumMeshes; ++i) {
            const unsigned int aiIndex = node->mMeshes[i];
            if (aiIndex >= meshes.size() || meshes[aiIndex].mesh == 0) continue;
            const ImportedMesh& m = meshes[aiIndex];
            out.meshes.push_back({ m.mesh, m.texture });

            // Caja del modelo: las 8 esquinas de la caja de la submalla, en espacio del modelo
            for (int c = 0; c < 8; ++c) {
                const glm::vec3 corner((c & 1) ? m.aabbMax.x : m.aabbMin.x,
                    (c & 2) ? m.aabbMax.y : m.aabbMin.y,
                    (c & 4) ? m.aabbMax.z : m.aabbMin.z);
                const glm::vec3 p(global * glm::vec4(corner, 1.0f));
                minV = glm::min(minV, p);
                maxV = glm::max(maxV, p);
            }
        }

        for (unsigned int c = 0; c < node->mNumChildren; ++c) {
            const aiNode* child = node->mChildren[c];

            // Nodos auxiliares de Assimp ("Chimney$AssimpFbx$_Rotation"...): su transform
            // se acumula en el primer nodo real que cuelga de ellos (igual que Geometria)
            if (std::string(child->mName.C_Str()).find("$AssimpFbx$") != std::string::npos && child->mNumMeshes == 0) {
                glm::mat4 helper = ToGlm(child->mTransformation);
                const aiNode* cur = child;
                while (cur->mNumChildren == 1 && cur->mNumMeshes == 0 &&
                    std::string(cur->mChildren[0]->mName.C_Str()).find("$AssimpFbx$") != std::string::npos) {
                    cur = cur->mChildren[0];
                    helper = helper * ToGlm(cur->mTransformation);
                }
                for (unsigned int g = 0; g < cur->mNumChildren; ++g) {
                    out.children.emplace_back();
                    BuildNode(cur->mChildren[g], helper, global, meshes, out.children.back(), minV, maxV);
                }
                continue;
            }

            out.children.emplace_back();
            BuildNode(child, glm::mat4(1.0f), global, meshes, out.children.back(), minV, maxV);
        }
    }

    // Copia los datos de un aiMesh a un ResourceMesh. Solo se guardan triángulos
    // (las líneas y puntos, como "Line002" de la Street, se descartan).
    void CopyMeshData(const aiMesh* ai, ResourceMesh& mesh) {
        const unsigned int nv = ai->mNumVertices;

        const float* v = &ai->mVertices[0].x;                 // aiVector3D = 3 floats seguidos
        mesh.vertices.assign(v, v + nv * 3);

        mesh.normals.clear();
        if (ai->HasNormals()) {
            const float* n = &ai->mNormals[0].x;
            mesh.normals.assign(n, n + nv * 3);
        }

        mesh.texCoords.clear();
        if (ai->HasTextureCoords(0)) {                        // Assimp guarda UV como vec3: nos quedamos con (u, v)
            mesh.texCoords.reserve(nv * 2);
            for (unsigned int i = 0; i < nv; ++i) {
                mesh.texCoords.push_back(ai->mTextureCoords[0][i].x);
                mesh.texCoords.push_back(ai->mTextureCoords[0][i].y);
            }
        }

        mesh.indices.clear();
        mesh.indices.reserve(ai->mNumFaces * 3);
        for (unsigned int f = 0; f < ai->mNumFaces; ++f) {
            const aiFace& face = ai->mFaces[f];
            if (face.mNumIndices != 3) continue;
            mesh.indices.insert(mesh.indices.end(), face.mIndices, face.mIndices + 3);
        }

        mesh.ComputeAABB();
    }

    // Vacía la RAM de una malla (sus datos ya están en el .mesh)
    void ClearMeshData(ResourceMesh& mesh) {
        mesh.vertices.clear();  mesh.vertices.shrink_to_fit();
        mesh.normals.clear();   mesh.normals.shrink_to_fit();
        mesh.texCoords.clear(); mesh.texCoords.shrink_to_fit();
        mesh.indices.clear();   mesh.indices.shrink_to_fit();
    }

} // namespace

bool ResourceManager::ImportModel(const std::string& assetPath, Resource& resource,
    std::vector<UID>& outMeshUIDs) {
    ResourceModel& model = static_cast<ResourceModel&>(resource);
    const std::string absPath = ToAbsolute(assetPath);

    // 1. Abrir el FBX con Assimp (UNA sola vez)
    aiPropertyStore* props = aiCreatePropertyStore();
    aiSetImportPropertyInteger(props, AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, 0);
    const aiScene* scene = aiImportFileExWithProperties(absPath.c_str(),
        aiProcessPreset_TargetRealtime_MaxQuality, nullptr, props);
    aiReleasePropertyStore(props);
    if (!scene || !scene->HasMeshes() || !scene->mRootNode) {
        LOG("Importar modelo: no se puede leer '%s' (%s)", assetPath.c_str(), aiGetErrorString());
        if (scene) aiReleaseImport(scene);
        return false;
    }

    // 2. Texturas de los materiales: cada imagen se importa con ImportFile (tendrá su .meta)
    std::vector<UID> materialTextures(scene->mNumMaterials, 0);
    std::map<std::string, UID> importedImages;   // la misma imagen en varios materiales -> una vez
    for (unsigned int i = 0; i < scene->mNumMaterials; ++i) {
        aiString texPath;
        const aiMaterial* mat = scene->mMaterials[i];
        if (aiGetMaterialTexture(mat, aiTextureType_DIFFUSE, 0, &texPath) != AI_SUCCESS &&
            aiGetMaterialTexture(mat, aiTextureType_BASE_COLOR, 0, &texPath) != AI_SUCCESS) continue;
        if (texPath.length == 0) continue;

        if (scene->GetEmbeddedTexture(texPath.C_Str())) {
            LOG("Importar modelo: textura embebida '%s' (todavia no soportada)", texPath.C_Str());
            continue;
        }
        const std::string found = ResolveTexturePath(texPath.C_Str(), absPath);
        if (found.empty()) {
            LOG("Importar modelo: no se encuentra la textura '%s'", texPath.C_Str());
            continue;
        }
        const std::string relative = ToRelative(found);
        auto it = importedImages.find(relative);
        if (it == importedImages.end()) it = importedImages.emplace(relative, ImportOrRegister(relative)).first;
        materialTextures[i] = it->second;
    }

    // 3. Una ResourceMesh por submalla. Si el modelo ya se había importado, cada submalla
    //    reutiliza su UID del .meta (en el mismo orden que las da Assimp).
    const std::vector<UID> previousMeshUIDs = LoadMetaMeshes(assetPath);
    std::vector<ImportedMesh> meshes(scene->mNumMeshes);
    std::vector<ResourceMesh*> created;
    for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
        const aiMesh* ai = scene->mMeshes[m];
        if (!ai || ai->mNumVertices == 0 || !ai->HasFaces()) continue;

        UID uid = (m < previousMeshUIDs.size()) ? previousMeshUIDs[m] : 0;
        Resource* existing = GetResource(uid);
        if (existing && existing->GetType() != Resource::Type::Mesh) { existing = nullptr; uid = 0; }
        ResourceMesh* mesh = static_cast<ResourceMesh*>(
            existing ? existing : CreateNewResource(Resource::Type::Mesh, uid));
        if (!mesh) continue;
        mesh->SetAssetsFile(assetPath);

        CopyMeshData(ai, *mesh);
        if (mesh->indices.empty()) {          // no tenía triángulos (una línea, por ejemplo)
            if (!existing) resources.erase(mesh->GetUID());
            continue;
        }

        meshes[m].mesh = mesh->GetUID();
        meshes[m].texture = (ai->mMaterialIndex < materialTextures.size()) ? materialTextures[ai->mMaterialIndex] : 0;
        meshes[m].aabbMin = mesh->aabbMin;
        meshes[m].aabbMax = mesh->aabbMax;
        created.push_back(mesh);
    }

    // 4. Jerarquía de nodos + caja del modelo entero (para centrarlo y escalarlo)
    glm::vec3 minV(FLT_MAX), maxV(-FLT_MAX);
    model.root = ModelNodeData();
    BuildNode(scene->mRootNode, glm::mat4(1.0f), glm::mat4(1.0f), meshes, model.root, minV, maxV);
    if (minV.x <= maxV.x) {
        model.center = (minV + maxV) * 0.5f;
        model.radius = glm::length(maxV - model.center);
        if (model.radius < 0.0001f) model.radius = 1.0f;
    }
    aiReleaseImport(scene);   // a partir de aquí ya no se necesita Assimp

    // 5. Guardar en Library/: un .mesh por submalla y el .model
    bool ok = true;
    for (ResourceMesh* mesh : created) {
        ok = mesh->SaveToFile(mesh->GetLibraryFile()) && ok;
        if (!mesh->IsLoadedToMemory()) ClearMeshData(*mesh);   // ya está en el fichero
    }
    ok = model.SaveToFile(model.GetLibraryFile()) && ok;
    if (!model.IsLoadedToMemory()) model.root = ModelNodeData();

    // 6. UIDs de las submallas, en el orden de Assimp (0 = descartada), para el .meta
    outMeshUIDs.clear();
    for (const ImportedMesh& m : meshes) outMeshUIDs.push_back(m.mesh);

    LOG("Modelo '%s' importado: %zu submallas, %zu texturas", assetPath.c_str(),
        created.size(), importedImages.size());
    return ok;
}

// ?????????????????????????????????????????????
// texturas que usa un modelo (para copiarlas a assets/ junto a él)
// ?????????????????????????????????????????????

std::vector<std::string> ResourceManager::FindModelTextures(const std::string& absModelPath) {
    std::vector<std::string> found;
    const aiScene* scene = aiImportFile(absModelPath.c_str(), 0);   // sin post-proceso: solo miramos los materiales
    if (!scene) return found;

    for (unsigned int i = 0; i < scene->mNumMaterials; ++i) {
        aiString texPath;
        const aiMaterial* mat = scene->mMaterials[i];
        if (aiGetMaterialTexture(mat, aiTextureType_DIFFUSE, 0, &texPath) != AI_SUCCESS &&
            aiGetMaterialTexture(mat, aiTextureType_BASE_COLOR, 0, &texPath) != AI_SUCCESS) continue;
        if (texPath.length == 0 || scene->GetEmbeddedTexture(texPath.C_Str())) continue;   // embebida: no hay fichero

        const std::string path = ResolveTexturePath(texPath.C_Str(), absModelPath);   // la misma búsqueda que al importar
        if (!path.empty() && std::find(found.begin(), found.end(), path) == found.end()) found.push_back(path);
    }
    aiReleaseImport(scene);
    return found;
}