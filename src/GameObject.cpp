#include "GameObject.h"
#include "ComponentTransform.h"
#include "ComponentMesh.h"
#include "ComponentTexture.h"
#include "ComponentCamera.h"
#include <algorithm>
#include <random>

uint32_t GameObject::GenerateUID() {
    static std::mt19937 generator{ std::random_device{}() };//generador del num aleatorio y cada vez de llamarlo que la genera un num random nuevo 
    std::uniform_int_distribution<uint32_t>dist(1u, UINT32_MAX); //num min es 1 en vez de 0, max es el limite de la variable tipo uint
    return dist(generator); //sacar el num
}

GameObject::GameObject(const std::string& name, GameObject* parent) :uid(GenerateUID()), name(name), parent(parent) {
    transform = static_cast<ComponentTransform*>(CreateComponent(ComponentType::TRANSFORM));
}

Component* GameObject::CreateComponent(ComponentType type) {
    // Un GameObject sólo tiene un componente de cada tipo
    for (const auto& comp : components) {
        if (comp->GetType() == type) return comp.get();
    }

    std::unique_ptr<Component> comp;
    switch (type) {
    case ComponentType::TRANSFORM: comp = std::make_unique<ComponentTransform>(this); break;
    case ComponentType::MESH:      comp = std::make_unique<ComponentMesh>(this);      break;
    case ComponentType::TEXTURE:   comp = std::make_unique<ComponentTexture>(this);   break;
    case ComponentType::CAMERA:    comp = std::make_unique<ComponentCamera>(this);    break;
    default: return nullptr;
    }
    components.push_back(std::move(comp));
    return components.back().get();
}

bool GameObject::RemoveComponent(ComponentType type) {
    if (type == ComponentType::TRANSFORM) return false;
    auto it = std::find_if(components.begin(), components.end(),
        [type](const std::unique_ptr<Component>& c) { return c->GetType() == type; });
    if (it == components.end()) return false;
    components.erase(it);
    return true;
}

bool GameObject::HasComponent(ComponentType type) const {
    for (const auto& comp : components) {
        if (comp->GetType() == type) return true;
    }
    return false;
}

void GameObject::Update(float deltaTime) {
    for (const auto& comp : components) {
        if (comp->IsActive()) comp->Update(deltaTime);
    }
    for (const auto& child : children) child->Update(deltaTime);
}

std::shared_ptr<GameObject> GameObject::Clone(GameObject* newParent) const {
    auto copy = std::make_shared<GameObject>(name, newParent);
    copy->filePath = filePath;
    copy->visible = visible;
    // Se copian solo los componentes que tiene
    for (const auto& comp : components) {
        Component* dst = copy->CreateComponent(comp->GetType());
        switch (comp->GetType()) {
        case ComponentType::TRANSFORM:
            static_cast<ComponentTransform*>(dst)->CopyFrom(*static_cast<const ComponentTransform*>(comp.get())); break;
        case ComponentType::MESH:
            static_cast<ComponentMesh*>(dst)->CopyFrom(*static_cast<const ComponentMesh*>(comp.get())); break;
        case ComponentType::TEXTURE:
            static_cast<ComponentTexture*>(dst)->CopyFrom(*static_cast<const ComponentTexture*>(comp.get())); break;
        case ComponentType::CAMERA:
            static_cast<ComponentCamera*>(dst)->CopyFrom(*static_cast<const ComponentCamera*>(comp.get())); break;
        default: break;
        }
    }
    copy->children.reserve(children.size());
    for (const auto& child : children) {
        copy->children.push_back(child->Clone(copy.get()));
    }
    return copy;
}

glm::mat4 GameObject::GetWorldMatrix() const {
    glm::mat4 world(1.0f);
    for (const GameObject* o = this; o; o = o->parent) {
        world = o->transform->GetLocalMatrix() * world;
    }
    return world;
}

bool GameObject::IsSelfOrDescendantOf(const GameObject* ancestor) const {
    for (const GameObject* p = this; p; p = p->parent) {
        if (p == ancestor) return true;
    }
    return false;
}

bool GameObject::IsVisibleInHierarchy() const {
    for (const GameObject* p = this; p; p = p->parent) {
        if (!p->visible) return false;
    }
    return true;
}
