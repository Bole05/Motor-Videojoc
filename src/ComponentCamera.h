#pragma once

#include <glm/glm.hpp>
#include "Component.h"

// Los 6 planos de una camara (normal hacia dentro)
struct Frustum {
    glm::vec4 planes[6];

    // Gribb-Hartmann, desde proyeccion * vista
    void FromMatrix(const glm::mat4& viewProjection);
    // false si la caja queda fuera
    bool IntersectsAABB(const glm::vec3& mn, const glm::vec3& mx) const;
};

// Camara en perspectiva. Mira hacia -Z local del GameObject.
class ComponentCamera : public Component {
public:
    static constexpr ComponentType TYPE = ComponentType::CAMERA;

    explicit ComponentCamera(GameObject* owner) : Component(owner, TYPE) {}

    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix(float aspect) const;

    glm::vec3 GetPosition() const;
    glm::vec3 GetForward() const;

    // Frustum y sus 8 esquinas (para dibujarlo)
    Frustum GetFrustum(float aspect) const;
    void GetFrustumCorners(float aspect, glm::vec3 out[8]) const;

    void CopyFrom(const ComponentCamera& other);

    float fov = 60.0f;   // grados (vertical)
    float nearPlane = 0.1f;
    float farPlane = 100.0f;
    bool frustumCulling = true;   // descarta lo que queda fuera de su frustum
};
