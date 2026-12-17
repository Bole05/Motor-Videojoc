#include "ComponentMesh.h"
#include "Geometria.h"

bool ComponentMesh::HasGeometry() const {
    return geometry && geometry->HasMesh() && !meshIndices.empty();
}

unsigned int ComponentMesh::GetVertexCount() const {
    unsigned int count = 0;
    if (geometry) for (unsigned int idx : meshIndices) count += geometry->GetMeshVertices(idx);
    return count;
}

unsigned int ComponentMesh::GetTriangleCount() const {
    unsigned int count = 0;
    if (geometry) for (unsigned int idx : meshIndices) count += geometry->GetMeshTriangles(idx);
    return count;
}

void ComponentMesh::CopyFrom(const ComponentMesh& other) {
    SetActive(other.IsActive());
    resourceRefs.clear();
    if (!other.resourceRefs.empty()) {
        SetMeshResources(other.resourceRefs);   // pide los mismos recursos: el contador sube
    }
    else {
        geometry = other.geometry;          // la geometría de GPU se comparte, no se duplica
        meshIndices = other.meshIndices;
    }
    color = other.color;
    wireframe = other.wireframe;
}

bool ComponentMesh::SetMeshResources(const std::vector<ModelMeshRef>& refs) {
    auto geom = std::make_shared<Geometria>();
    if (!geom->LoadFromResources(refs)) {
        geometry.reset();
        meshIndices.clear();
        resourceRefs.clear();
        return false;
    }
    geometry = geom;            // la Geometria anterior (si había) se destruye y suelta sus recursos
    resourceRefs = refs;
    meshIndices.clear();
    for (unsigned int i = 0; i < geom->GetMeshCount(); ++i) meshIndices.push_back(i);
    return true;
}