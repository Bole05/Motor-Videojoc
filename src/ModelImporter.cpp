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
#include <set>

namespace fs = std::filesystem;

namespace {

    // Assimp: filas -> glm: columnas
    glm::mat4 ToGlm(const aiMatrix4x4& m) {
        return glm::transpose(glm::make_mat4(&m.a1));
    }

    // Quita la correccion de ejes de los FBX de Blender (-90 en X, escala 100)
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

    // Busca la imagen de un material en carpetas habituales (ruta absoluta o "")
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

    struct ImportedMesh {
        UID mesh = 0;   // 0 = descartada
        UID texture = 0;
        glm::vec3 aabbMin = glm::vec3(0.0f);
        glm::vec3 aabbMax = glm::vec3(0.0f);
    };

    // Nodos que no se importan (camaras / luces, segun las opciones)
    bool IsSkipped(const aiNode* node, const std::set<std::string>& skip) {
        return node->mNumMeshes == 0 && skip.count(node->mName.C_Str()) > 0;
    }

    // aiNode -> ModelNodeData (recursivo), acumulando la caja del modelo
    void BuildNode(const aiNode* node, const glm::mat4& pendingLocal, const glm::mat4& parentGlobal,
        const std::vector<ImportedMesh>& meshes, const std::set<std::string>& skip, ModelNodeData& out,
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

            // Nodos auxiliares $AssimpFbx$: su transform pasa al primer nodo real
            if (std::string(child->mName.C_Str()).find("$AssimpFbx$") != std::string::npos && child->mNumMeshes == 0) {
                glm::mat4 helper = ToGlm(child->mTransformation);
                const aiNode* cur = child;
                while (cur->mNumChildren == 1 && cur->mNumMeshes == 0 &&
                    std::string(cur->mChildren[0]->mName.C_Str()).find("$AssimpFbx$") != std::string::npos) {
                    cur = cur->mChildren[0];
                    helper = helper * ToGlm(cur->mTransformation);
                }
                for (unsigned int g = 0; g < cur->mNumChildren; ++g) {
                    if (IsSkipped(cur->mChildren[g], skip)) continue;
                    out.children.emplace_back();
                    BuildNode(cur->mChildren[g], helper, global, meshes, skip, out.children.back(), minV, maxV);
                }
                continue;
            }

            if (IsSkipped(child, skip)) continue;
            out.children.emplace_back();
            BuildNode(child, glm::mat4(1.0f), global, meshes, skip, out.children.back(), minV, maxV);
        }
    }

    // aiMesh -> ResourceMesh (solo triangulos)
    void CopyMeshData(const aiMesh* ai, ResourceMesh& mesh) {
        const unsigned int nv = ai->mNumVertices;

        const float* v = &ai->mVertices[0].x;
        mesh.vertices.assign(v, v + nv * 3);

        mesh.normals.clear();
        if (ai->HasNormals()) {
            const float* n = &ai->mNormals[0].x;
            mesh.normals.assign(n, n + nv * 3);
        }

        mesh.texCoords.clear();
        if (ai->HasTextureCoords(0)) {   // UV: (u, v)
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

    void ClearMeshData(ResourceMesh& mesh) {
        mesh.vertices.clear();  mesh.vertices.shrink_to_fit();
        mesh.normals.clear();   mesh.normals.shrink_to_fit();
        mesh.texCoords.clear(); mesh.texCoords.shrink_to_fit();
        mesh.indices.clear();   mesh.indices.shrink_to_fit();
    }

}

bool ResourceManager::ImportModel(const std::string& assetPath, Resource& resource,
    std::vector<UID>& outMeshUIDs) {
    ResourceModel& model = static_cast<ResourceModel&>(resource);
    const std::string absPath = ToAbsolute(assetPath);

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

    // Texturas de los materiales
    std::vector<UID> materialTextures(scene->mNumMaterials, 0);
    std::map<std::string, UID> importedImages;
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

    // Una ResourceMesh por submalla (reutiliza los UIDs del .meta)
    const std::vector<UID> previousMeshUIDs = LoadMetaMeshes(assetPath);
    std::vector<ImportedMesh> meshes(scene->mNumMeshes);
    std::vector<ResourceMesh*> created;
    for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
        const aiMesh* ai = scene->mMeshes[m];
        if (!ai || ai->mNumVertices == 0 || !ai->HasFaces()) continue;

        UID uid = (m < previousMeshUIDs.size()) ? previousMeshUIDs[m] : 0;
        Resource* existing = GetResource(uid);
        if (existing && existing->GetType() != Resource::Type::Mesh) { existing = nullptr; uid = 0; }

        // Malla en uso: sus datos no cambian con las opciones y otros apuntan a ellos, no se toca
        if (existing && existing->IsLoadedToMemory()) {
            const ResourceMesh& used = static_cast<const ResourceMesh&>(*existing);
            meshes[m].mesh = uid;
            meshes[m].texture = (ai->mMaterialIndex < materialTextures.size()) ? materialTextures[ai->mMaterialIndex] : 0;
            meshes[m].aabbMin = used.aabbMin;
            meshes[m].aabbMax = used.aabbMax;
            continue;
        }
        ResourceMesh* mesh = static_cast<ResourceMesh*>(
            existing ? existing : CreateNewResource(Resource::Type::Mesh, uid));
        if (!mesh) continue;
        mesh->SetAssetsFile(assetPath);

        CopyMeshData(ai, *mesh);
        if (mesh->indices.empty()) {
            if (!existing) resources.erase(mesh->GetUID());
            continue;
        }

        meshes[m].mesh = mesh->GetUID();
        meshes[m].texture = (ai->mMaterialIndex < materialTextures.size()) ? materialTextures[ai->mMaterialIndex] : 0;
        meshes[m].aabbMin = mesh->aabbMin;
        meshes[m].aabbMax = mesh->aabbMax;
        created.push_back(mesh);
    }

    // Camaras y luces que no se importan (y sus nodos ".Target")
    const ModelImportOptions& options = model.options;
    std::set<std::string> skip;
    if (options.ignoreCameras) {
        for (unsigned int i = 0; i < scene->mNumCameras; ++i) {
            skip.insert(scene->mCameras[i]->mName.C_Str());
            skip.insert(std::string(scene->mCameras[i]->mName.C_Str()) + ".Target");
        }
    }
    if (options.ignoreLights) {
        for (unsigned int i = 0; i < scene->mNumLights; ++i) {
            skip.insert(scene->mLights[i]->mName.C_Str());
            skip.insert(std::string(scene->mLights[i]->mName.C_Str()) + ".Target");
        }
    }

    // Jerarquia y caja del modelo
    glm::vec3 minV(FLT_MAX), maxV(-FLT_MAX);
    model.root = ModelNodeData();
    BuildNode(scene->mRootNode, glm::mat4(1.0f), glm::mat4(1.0f), meshes, skip, model.root, minV, maxV);
    if (minV.x <= maxV.x) {
        model.center = (minV + maxV) * 0.5f;
        model.radius = glm::length(maxV - model.center);
        if (model.radius < 0.0001f) model.radius = 1.0f;
    }

    // Ejes: Z arriba -> Y arriba (giro de -90 grados en X sobre la raiz)
    if (options.upAxis == 1) {
        const glm::mat4 toYUp = glm::rotate(glm::mat4(1.0f), glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        model.root.transform = toYUp * model.root.transform;
        model.center = glm::vec3(toYUp * glm::vec4(model.center, 1.0f));
    }
    model.scale = (options.globalScale > 0.0f) ? options.globalScale : 1.0f;
    aiReleaseImport(scene);

    // Guardar en Library
    bool ok = true;
    for (ResourceMesh* mesh : created) {
        ok = mesh->SaveToFile(mesh->GetLibraryFile()) && ok;
        if (!mesh->IsLoadedToMemory()) ClearMeshData(*mesh);
    }
    ok = model.SaveToFile(model.GetLibraryFile()) && ok;
    if (!model.IsLoadedToMemory()) model.root = ModelNodeData();

    // UIDs de las submallas en orden de Assimp (0 = descartada)
    outMeshUIDs.clear();
    for (const ImportedMesh& m : meshes) outMeshUIDs.push_back(m.mesh);

    LOG("Modelo '%s' importado: %zu submallas, %zu texturas", assetPath.c_str(),
        created.size(), importedImages.size());
    return ok;
}

// ---------------------------------------------
// Texturas que usa un modelo
// ---------------------------------------------

std::vector<std::string> ResourceManager::FindModelTextures(const std::string& absModelPath) {
    std::vector<std::string> found;
    const aiScene* scene = aiImportFile(absModelPath.c_str(), 0);   // sin post-proceso
    if (!scene) return found;

    for (unsigned int i = 0; i < scene->mNumMaterials; ++i) {
        aiString texPath;
        const aiMaterial* mat = scene->mMaterials[i];
        if (aiGetMaterialTexture(mat, aiTextureType_DIFFUSE, 0, &texPath) != AI_SUCCESS &&
            aiGetMaterialTexture(mat, aiTextureType_BASE_COLOR, 0, &texPath) != AI_SUCCESS) continue;
        if (texPath.length == 0 || scene->GetEmbeddedTexture(texPath.C_Str())) continue;

        const std::string path = ResolveTexturePath(texPath.C_Str(), absModelPath);
        if (!path.empty() && std::find(found.begin(), found.end(), path) == found.end()) found.push_back(path);
    }
    aiReleaseImport(scene);
    return found;
}