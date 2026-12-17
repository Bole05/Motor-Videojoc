#include "ComponentCamera.h"
#include "GameObject.h"
#include <glm/gtc/matrix_transform.hpp>

void Frustum::FromMatrix(const glm::mat4& m) {
    // Filas de la matriz (glm guarda por columnas)
    const glm::vec4 row0(m[0][0], m[1][0], m[2][0], m[3][0]);
    const glm::vec4 row1(m[0][1], m[1][1], m[2][1], m[3][1]);
    const glm::vec4 row2(m[0][2], m[1][2], m[2][2], m[3][2]);
    const glm::vec4 row3(m[0][3], m[1][3], m[2][3], m[3][3]);

    planes[0] = row3 + row0;
    planes[1] = row3 - row0;
    planes[2] = row3 + row1;
    planes[3] = row3 - row1;
    planes[4] = row3 + row2;
    planes[5] = row3 - row2;

    for (glm::vec4& plane : planes) plane /= glm::length(glm::vec3(plane));
}

bool Frustum::IntersectsAABB(const glm::vec3& mn, const glm::vec3& mx) const {
    for (const glm::vec4& plane : planes) {
        const glm::vec3 normal(plane);
        // Esquina mas hacia dentro del plano
        const glm::vec3 positive(normal.x >= 0.0f ? mx.x : mn.x,
                                 normal.y >= 0.0f ? mx.y : mn.y,
                                 normal.z >= 0.0f ? mx.z : mn.z);
        if (glm::dot(normal, positive) + plane.w < 0.0f) return false;
    }
    return true;
}

glm::vec3 ComponentCamera::GetPosition() const {
    return glm::vec3(GetOwner()->GetWorldMatrix()[3]);
}

glm::vec3 ComponentCamera::GetForward() const {
    return -glm::normalize(glm::vec3(GetOwner()->GetWorldMatrix()[2]));
}

glm::mat4 ComponentCamera::GetViewMatrix() const {
    const glm::mat4 world = GetOwner()->GetWorldMatrix();
    const glm::vec3 position(world[3]);
    const glm::vec3 forward = -glm::normalize(glm::vec3(world[2]));
    const glm::vec3 up = glm::normalize(glm::vec3(world[1]));
    return glm::lookAt(position, position + forward, up);
}

glm::mat4 ComponentCamera::GetProjectionMatrix(float aspect) const {
    return glm::perspective(glm::radians(fov), aspect, nearPlane, farPlane);
}

Frustum ComponentCamera::GetFrustum(float aspect) const {
    Frustum frustum;
    frustum.FromMatrix(GetProjectionMatrix(aspect) * GetViewMatrix());
    return frustum;
}

void ComponentCamera::GetFrustumCorners(float aspect, glm::vec3 out[8]) const {
    // Esquinas de la pantalla (-1..1) llevadas al mundo
    const glm::mat4 inv = glm::inverse(GetProjectionMatrix(aspect) * GetViewMatrix());
    for (int i = 0; i < 8; ++i) {
        const glm::vec4 ndc((i & 1) ? 1.0f : -1.0f, (i & 2) ? 1.0f : -1.0f, (i & 4) ? 1.0f : -1.0f, 1.0f);
        const glm::vec4 p = inv * ndc;
        out[i] = glm::vec3(p) / p.w;
    }
}

void ComponentCamera::CopyFrom(const ComponentCamera& other) {
    SetActive(other.IsActive());
    fov = other.fov;
    nearPlane = other.nearPlane;
    farPlane = other.farPlane;
    frustumCulling = other.frustumCulling;
}
