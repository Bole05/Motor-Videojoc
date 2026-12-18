#include "UndoSystem.h"
#include <utility>

void UndoSystem::Reset(const SceneList& scene, uint32_t selectedUID) {
    undoStack.clear();
    redoStack.clear();
    cache = SceneResourceCache();
    SceneSerializer::CollectResources(scene, cache);
    baseline = { SceneSerializer::ToString(scene), selectedUID };
}

void UndoSystem::Clear() {
    undoStack.clear();
    redoStack.clear();
    baseline = Snapshot();
    cache = SceneResourceCache();
}

bool UndoSystem::Commit(const SceneList& scene, uint32_t selectedUID) {
    std::string current = SceneSerializer::ToString(scene);
    if (current == baseline.scene) return false;

    SceneSerializer::CollectResources(scene, cache);

    undoStack.push_back(std::move(baseline));
    if (undoStack.size() > maxSteps) undoStack.pop_front();
    redoStack.clear();

    baseline = { std::move(current), selectedUID };
    return true;
}

bool UndoSystem::Undo(SceneList& scene, uint32_t& selectedUID) {
    Commit(scene, selectedUID);
    return Step(undoStack, redoStack, scene, selectedUID);
}

bool UndoSystem::Redo(SceneList& scene, uint32_t& selectedUID) {
    Commit(scene, selectedUID);
    return Step(redoStack, undoStack, scene, selectedUID);
}

bool UndoSystem::Step(std::deque<Snapshot>& from, std::deque<Snapshot>& to,
    SceneList& scene, uint32_t& selectedUID) {
    if (from.empty()) return false;

    SceneList restored;
    if (!SceneSerializer::FromString(from.back().scene, restored, cache)) return false;

    to.push_back({ std::move(baseline.scene), selectedUID });
    if (to.size() > maxSteps) to.pop_front();

    selectedUID = from.back().selectedUID;
    from.pop_back();

    scene = std::move(restored);

    baseline = { SceneSerializer::ToString(scene), selectedUID };
    return true;
}