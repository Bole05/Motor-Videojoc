#include "UndoSystem.h"
#include <utility>

void UndoSystem::Reset(const SceneList& scene, uint32_t selectedUID) {
    undoStack.clear();
    redoStack.clear();
    cache = SceneResourceCache();                       // vaciar el almac谷n
    SceneSerializer::CollectResources(scene, cache);    // y llenarlo con lo de ahora
    baseline = { SceneSerializer::ToString(scene), selectedUID };
}

bool UndoSystem::Commit(const SceneList& scene, uint32_t selectedUID) {
    std::string current = SceneSerializer::ToString(scene);
    if (current == baseline.scene) return false;        // nada ha cambiado

    SceneSerializer::CollectResources(scene, cache);    // mallas nuevas al almac谷n

    undoStack.push_back(std::move(baseline));           // la foto de la mano, al mont車n
    if (undoStack.size() > maxSteps) undoStack.pop_front();   // tirar la m芍s vieja
    redoStack.clear();                                  // un cambio nuevo borra los rehacer

    baseline = { std::move(current), selectedUID };     // foto nueva en la mano
    return true;
}

bool UndoSystem::Undo(SceneList& scene, uint32_t& selectedUID) {
    Commit(scene, selectedUID);                         // por si quedaba un cambio sin guardar
    return Step(undoStack, redoStack, scene, selectedUID);
}

bool UndoSystem::Redo(SceneList& scene, uint32_t& selectedUID) {
    Commit(scene, selectedUID);
    return Step(redoStack, undoStack, scene, selectedUID);
}

bool UndoSystem::Step(std::deque<Snapshot>& from, std::deque<Snapshot>& to,
    SceneList& scene, uint32_t& selectedUID) {
    if (from.empty()) return false;                     // no hay nada que deshacer/rehacer

    // 1. Reconstruir la escena desde la foto de arriba
    SceneList restored;
    if (!SceneSerializer::FromString(from.back().scene, restored, cache)) return false;

    // 2. La foto actual va al otro mont車n (para poder volver)
    to.push_back({ std::move(baseline.scene), selectedUID });
    if (to.size() > maxSteps) to.pop_front();

    // 3. Coger la selecci車n de la foto y quitarla del mont車n
    selectedUID = from.back().selectedUID;
    from.pop_back();

    // 4. Sustituir la escena
    scene = std::move(restored);

    // 5. Foto nueva de lo reconstruido, para que el pr車ximo Commit compare bien
    baseline = { SceneSerializer::ToString(scene), selectedUID };
    return true;
}