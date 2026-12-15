#pragma once
#include <cstdint>
#include <deque>
#include <vector>

#include "GameObject.h"

class Scene;

// Undo/Redo del editor por snapshots de la escena.
//
// Un snapshot es la lista de los GameObject en preorden (cada padre antes que sus hijos), con sus
// datos (una copia del GameObject sin hijos) y el UID de su padre: con eso se reconstruye el arbol tal cual.
// Sus componentes Mesh y Material tienen pedidas sus mallas y texturas al ResourceManager, asi que el
// snapshot mantiene cargadas las de un objeto borrado (cuentan como referencias) y deshacer no las vuelve
// a cargar.
// La seleccion se guarda por UID.
class UndoHistory
{
public:
    // Toma el estado actual como punto de partida: el primer cambio apilara este en undo.
    void Reset(const Scene& scene, const GameObject* selected);

    // Llamar una vez por frame, con la UI ya construida. Aplica el undo/redo pedido y, si la escena
    // cambio, apila el estado anterior. Los cambios se agrupan: mientras haya un widget activo
    // (arrastrar un DragFloat, escribir un nombre) no se confirma nada, asi un arrastre entero es
    // un solo paso de undo. Al deshacer, selected pasa a apuntar al objeto restaurado (o nullptr).
    void Update(Scene& scene, GameObject*& selected);

    void RequestUndo() { wantUndo = true; }
    void RequestRedo() { wantRedo = true; }
    bool CanUndo() const { return !undoStack.empty(); }
    bool CanRedo() const { return !redoStack.empty(); }

    // Suelta todos los snapshots (y con ellos sus recursos). Llamar antes de destruir el contexto de GL.
    void Clear();

private:
    struct ObjectState {
        std::unique_ptr<GameObject> data;   // copia de sus datos y componentes, sin padre ni hijos
        uint64_t parentUid = 0;             // 0 = primer nivel
    };
    struct SceneState {
        std::vector<ObjectState> objects;   // preorden
        uint64_t selectedUid = 0;
    };

    static constexpr size_t UNDO_LIMIT = 30;

    std::deque<SceneState> undoStack, redoStack;
    SceneState committed;              // ultimo estado ya confirmado; se apila en undo al cambiar la escena
    bool wantUndo = false, wantRedo = false;

    static SceneState Capture(const Scene& scene, const GameObject* selected);
    static bool SameObjects(const std::vector<ObjectState>& a, const std::vector<ObjectState>& b);
    void Apply(SceneState& s, Scene& scene, GameObject*& selected);
};
