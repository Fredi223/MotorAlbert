#include "UndoHistory.h"

#include <unordered_map>
#include <imgui.h>

#include "Scene.h"

void UndoHistory::Reset(const Scene& scene, const GameObject* selected)
{
    committed = Capture(scene, selected);
}

UndoHistory::SceneState UndoHistory::Capture(const Scene& scene, const GameObject* selected)
{
    SceneState s;
    std::vector<GameObject*> objects;
    scene.GetAllObjects(objects);   // en preorden
    for (const GameObject* go : objects)
    {
        auto copy = std::make_unique<GameObject>();
        copy->CopyDataFrom(*go);
        s.objects.push_back({ std::move(copy), go->parent ? go->parent->uid : 0 });
    }
    s.selectedUid = selected ? selected->uid : 0;
    return s;
}

bool UndoHistory::SameObjects(const std::vector<ObjectState>& a, const std::vector<ObjectState>& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].parentUid != b[i].parentUid || !a[i].data->SameData(*b[i].data)) return false;
    return true;
}

// Sustituye la escena viva por el estado dado (que se consume).
void UndoHistory::Apply(SceneState& s, Scene& scene, GameObject*& selected)
{
    scene.Clear();

    // Preorden: el padre de cada objeto ya esta creado cuando llega el objeto.
    std::unordered_map<uint64_t, GameObject*> byUid{ { 0, &scene.root } };
    for (ObjectState& state : s.objects)
    {
        // El objeto guardado pasa a la escena tal cual (sus componentes ya apuntan a el como owner).
        std::unique_ptr<GameObject> go = std::move(state.data);
        GameObject* parent = byUid.at(state.parentUid);
        go->parent = parent;
        byUid[go->uid] = go.get();
        parent->children.push_back(std::move(go));
    }
    scene.UpdateTransforms();

    const auto sel = byUid.find(s.selectedUid);
    selected = (s.selectedUid != 0 && sel != byUid.end()) ? sel->second : nullptr;
    scene.structureDirty = true;
    committed = Capture(scene, selected);   // evita registrar la restauracion como un cambio
}

void UndoHistory::Update(Scene& scene, GameObject*& selected)
{
    const bool canEdit = !ImGui::IsAnyItemActive() && !ImGui::GetIO().WantTextInput;

    if (canEdit && wantUndo && !undoStack.empty()) {
        SceneState target = std::move(undoStack.back());
        undoStack.pop_back();
        redoStack.push_back(std::move(committed));
        Apply(target, scene, selected);
    }
    else if (canEdit && wantRedo && !redoStack.empty()) {
        SceneState target = std::move(redoStack.back());
        redoStack.pop_back();
        undoStack.push_back(std::move(committed));
        Apply(target, scene, selected);
    }
    wantUndo = wantRedo = false;

    SceneState current = Capture(scene, selected);
    if (SameObjects(current.objects, committed.objects)) {
        committed.selectedUid = current.selectedUid;   // la seleccion previa al cambio es la que se recupera al deshacer
        return;
    }
    if (!ImGui::IsAnyItemActive()) {
        undoStack.push_back(std::move(committed));
        while (undoStack.size() > UNDO_LIMIT) undoStack.pop_front();
        redoStack.clear();
        committed = std::move(current);
    }
}

void UndoHistory::Clear()
{
    undoStack.clear();
    redoStack.clear();
    committed = SceneState{};
}
