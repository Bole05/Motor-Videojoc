#pragma once
#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include "SceneSerializer.h"

class UndoSystem {
public:
    using SceneList = SceneSerializer::SceneList;

    explicit UndoSystem(size_t maxSteps = 50) : maxSteps(maxSteps) {}

    // Borra el historial y toma la escena actual como punto de partida
    void Reset(const SceneList& scene, uint32_t selectedUID);

    // Si la escena ha cambiado desde la ¨²ltima foto, guarda la anterior. true = hab¨ªa cambios
    bool Commit(const SceneList& scene, uint32_t selectedUID);

    // Apunta qu¨¦ est¨¢ seleccionado ahora (sin crear un paso de deshacer)
    void TrackSelection(uint32_t selectedUID) { baseline.selectedUID = selectedUID; }

    // selectedUID: entra la selecci¨®n actual, sale la del estado restaurado
    bool Undo(SceneList& scene, uint32_t& selectedUID);
    bool Redo(SceneList& scene, uint32_t& selectedUID);

    bool CanUndo() const { return !undoStack.empty(); }
    bool CanRedo() const { return !redoStack.empty(); }
    size_t GetUndoCount() const { return undoStack.size(); }
    size_t GetRedoCount() const { return redoStack.size(); }

    SceneResourceCache& GetCache() { return cache; }

private:
    // Una "foto" de la escena
    struct Snapshot {
        std::string scene;          // la escena en texto (ToString)
        uint32_t selectedUID = 0;   // qu¨¦ objeto estaba seleccionado
    };

    // Undo y Redo hacen lo mismo, cambiando qu¨¦ mont¨®n es cu¨¢l
    bool Step(std::deque<Snapshot>& from, std::deque<Snapshot>& to,
        SceneList& scene, uint32_t& selectedUID);

    std::deque<Snapshot> undoStack;   // mont¨®n de deshacer
    std::deque<Snapshot> redoStack;   // mont¨®n de rehacer
    Snapshot baseline;                // la foto en la mano (estado actual)
    SceneResourceCache cache;         // el almac¨¦n de mallas (parte A)
    size_t maxSteps;                  // m¨¢ximo de pasos guardados
};