#include "Octree.h"
#include "ComponentCamera.h"
#include <glad/glad.h>
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace {

    bool Contains(const glm::vec3& outerMin, const glm::vec3& outerMax, const glm::vec3& mn, const glm::vec3& mx) {
        return glm::all(glm::greaterThanEqual(mn, outerMin)) && glm::all(glm::lessThanEqual(mx, outerMax));
    }

    bool RayHitsBox(const glm::vec3& o, const glm::vec3& d, const glm::vec3& mn, const glm::vec3& mx) {
        float t0 = 0.0f, t1 = FLT_MAX;
        for (int i = 0; i < 3; ++i) {
            if (std::fabs(d[i]) < 1e-12f) {
                if (o[i] < mn[i] || o[i] > mx[i]) return false;
                continue;
            }
            float a = (mn[i] - o[i]) / d[i];
            float b = (mx[i] - o[i]) / d[i];
            if (a > b) std::swap(a, b);
            t0 = (std::max)(t0, a);
            t1 = (std::min)(t1, b);
            if (t0 > t1) return false;
        }
        return true;
    }

    void DrawBox(const glm::vec3& mn, const glm::vec3& mx) {
        glm::vec3 c[8];
        for (int i = 0; i < 8; ++i) c[i] = glm::vec3((i & 1) ? mx.x : mn.x, (i & 2) ? mx.y : mn.y, (i & 4) ? mx.z : mn.z);
        static const int edges[12][2] = { {0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7} };
        for (const auto& e : edges) {
            glVertex3f(c[e[0]].x, c[e[0]].y, c[e[0]].z);
            glVertex3f(c[e[1]].x, c[e[1]].y, c[e[1]].z);
        }
    }

}

void Octree::Clear() {
    root.reset();
    nodeCount = 0;
    itemCount = 0;
}

void Octree::Build(std::vector<Item> items) {
    Clear();
    if (items.empty()) return;

    glm::vec3 mn(FLT_MAX), mx(-FLT_MAX);
    for (const Item& item : items) {
        mn = glm::min(mn, item.min);
        mx = glm::max(mx, item.max);
    }
    const glm::vec3 pad = (mx - mn) * 0.01f + glm::vec3(0.001f);

    root = std::make_unique<Node>();
    root->min = mn - pad;
    root->max = mx + pad;
    nodeCount = 1;
    itemCount = (int)items.size();
    for (Item& item : items) Insert(*root, std::move(item), 0);
}

void Octree::Subdivide(Node& node) {
    const glm::vec3 center = (node.min + node.max) * 0.5f;
    for (int i = 0; i < 8; ++i) {
        auto child = std::make_unique<Node>();
        child->min = glm::vec3((i & 1) ? center.x : node.min.x, (i & 2) ? center.y : node.min.y, (i & 4) ? center.z : node.min.z);
        child->max = glm::vec3((i & 1) ? node.max.x : center.x, (i & 2) ? node.max.y : center.y, (i & 4) ? node.max.z : center.z);
        node.children[i] = std::move(child);
    }
    nodeCount += 8;
}

void Octree::Insert(Node& node, Item item, int depth) {
    if (node.IsLeaf()) {
        if (node.items.size() < MAX_ITEMS || depth >= MAX_DEPTH) {
            node.items.push_back(std::move(item));
            return;
        }
        // Lleno: se divide en 8
        Subdivide(node);
        std::vector<Item> previous = std::move(node.items);
        node.items.clear();
        for (Item& old : previous) Insert(node, std::move(old), depth);
    }

    // Al hijo que lo contiene entero; si no, se queda aqui
    for (const auto& child : node.children) {
        if (Contains(child->min, child->max, item.min, item.max)) {
            Insert(*child, std::move(item), depth + 1);
            return;
        }
    }
    node.items.push_back(std::move(item));
}

void Octree::CollectInFrustum(const Frustum& frustum, std::vector<const Item*>& out) const {
    if (root) CollectInFrustum(*root, frustum, out);
}

void Octree::CollectInFrustum(const Node& node, const Frustum& frustum, std::vector<const Item*>& out) const {
    if (!frustum.IntersectsAABB(node.min, node.max)) return;
    for (const Item& item : node.items) {
        if (frustum.IntersectsAABB(item.min, item.max)) out.push_back(&item);
    }
    if (!node.IsLeaf()) {
        for (const auto& child : node.children) CollectInFrustum(*child, frustum, out);
    }
}

void Octree::CollectOnRay(const glm::vec3& origin, const glm::vec3& dir, std::vector<const Item*>& out) const {
    if (root) CollectOnRay(*root, origin, dir, out);
}

void Octree::CollectOnRay(const Node& node, const glm::vec3& origin, const glm::vec3& dir, std::vector<const Item*>& out) const {
    if (!RayHitsBox(origin, dir, node.min, node.max)) return;
    for (const Item& item : node.items) {
        if (RayHitsBox(origin, dir, item.min, item.max)) out.push_back(&item);
    }
    if (!node.IsLeaf()) {
        for (const auto& child : node.children) CollectOnRay(*child, origin, dir, out);
    }
}

void Octree::Draw(const glm::vec3& color) const {
    if (!root) return;
    glColor3f(color.r, color.g, color.b);
    glBegin(GL_LINES);
    Draw(*root);
    glEnd();
}

void Octree::Draw(const Node& node) const {
    DrawBox(node.min, node.max);
    if (!node.IsLeaf()) {
        for (const auto& child : node.children) Draw(*child);
    }
}
