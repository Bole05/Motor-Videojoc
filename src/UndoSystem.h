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

    // Empieza el historial con la escena actual
    void Reset(const SceneList& scene, uint32_t selectedUID);
    // Vacía historial y caché (suelta mallas y texturas)
    void Clear();

    // Guarda un paso si la escena ha cambiado
    bool Commit(const SceneList& scene, uint32_t selectedUID);

    void TrackSelection(uint32_t selectedUID) { baseline.selectedUID = selectedUID; }

    // selectedUID: entra la seleccion actual, sale la restaurada
    bool Undo(SceneList& scene, uint32_t& selectedUID);
    bool Redo(SceneList& scene, uint32_t& selectedUID);

    bool CanUndo() const { return !undoStack.empty(); }
    bool CanRedo() const { return !redoStack.empty(); }
    size_t GetUndoCount() const { return undoStack.size(); }
    size_t GetRedoCount() const { return redoStack.size(); }

    SceneResourceCache& GetCache() { return cache; }

private:
    // Foto de la escena
    struct Snapshot {
        std::string scene;
        uint32_t selectedUID = 0;
    };

    bool Step(std::deque<Snapshot>& from, std::deque<Snapshot>& to,
        SceneList& scene, uint32_t& selectedUID);

    std::deque<Snapshot> undoStack;
    std::deque<Snapshot> redoStack;
    Snapshot baseline;   // estado actual
    SceneResourceCache cache;
    size_t maxSteps;
};