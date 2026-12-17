#pragma once

#include <glm/glm.hpp>
#include <memory>
#include <vector>

class GameObject;
struct Frustum;

// Octree con las AABB de las mallas: acelera el culling y la seleccion
class Octree {
public:
    struct Item {
        std::weak_ptr<GameObject> object;
        glm::vec3 min = glm::vec3(0.0f);
        glm::vec3 max = glm::vec3(0.0f);
    };

    void Build(std::vector<Item> items);
    void Clear();

    void CollectInFrustum(const Frustum& frustum, std::vector<const Item*>& out) const;
    void CollectOnRay(const glm::vec3& origin, const glm::vec3& dir, std::vector<const Item*>& out) const;

    void Draw(const glm::vec3& color) const;

    int GetNodeCount() const { return nodeCount; }
    int GetItemCount() const { return itemCount; }

private:
    struct Node {
        glm::vec3 min = glm::vec3(0.0f);
        glm::vec3 max = glm::vec3(0.0f);
        std::vector<Item> items;
        std::unique_ptr<Node> children[8];
        bool IsLeaf() const { return !children[0]; }
    };

    static constexpr size_t MAX_ITEMS = 4;
    static constexpr int MAX_DEPTH = 6;

    void Insert(Node& node, Item item, int depth);
    void Subdivide(Node& node);
    void CollectInFrustum(const Node& node, const Frustum& frustum, std::vector<const Item*>& out) const;
    void CollectOnRay(const Node& node, const glm::vec3& origin, const glm::vec3& dir, std::vector<const Item*>& out) const;
    void Draw(const Node& node) const;

    std::unique_ptr<Node> root;
    int nodeCount = 0;
    int itemCount = 0;
};
