#include "Simulation.h"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

#include "Logger.h"
#include "Scene.h"
#include "SceneSerializer.h"
#include "TimeManager.h"

void Simulation::Play(const Scene& scene)
{
    if (state == State::Paused)
    {
        state = State::Playing;
        Console::LogInfo("Play: continua (t = %.2f s)", Time::time);
        return;
    }
    if (state != State::Stopped) return;

    savedScene = SceneSerializer::ToJson(scene).dump();
    Time::StartGameClock();
    stepRequested = false;
    state = State::Playing;
    Console::LogInfo("Play: escena guardada en memoria (%zu bytes)", savedScene.size());
}

void Simulation::Pause()
{
    if (state != State::Playing) return;
    state = State::Paused;
    Console::LogInfo("Pause (t = %.2f s)", Time::time);
}

bool Simulation::Stop(Scene& scene)
{
    if (state == State::Stopped) return true;
    const nlohmann::json saved = nlohmann::json::parse(savedScene, nullptr, false);
    if (saved.is_discarded() || !SceneSerializer::FromJson(saved, scene))
    {
        Console::LogError("Stop: no se pudo restaurar la escena guardada al pulsar Play");
        return false;
    }
    state = State::Stopped;
    savedScene.clear();
    Time::deltaTime = 0.0f;
    Console::LogInfo("Stop: escena restaurada (%.2f s y %llu frames de juego)", Time::time, (unsigned long long)Time::frameCount);
    return true;
}

float Simulation::Tick(Scene& scene)
{
    if (state == State::Stopped) return 0.0f;

    // En Play el reloj de juego avanza lo que ha durado el frame real, escalado. En Pause no avanza,
    // salvo un frame fijo si se ha pulsado Step. frameCount cuenta tambien los frames de pausa.
    float dt = 0.0f;
    if (state == State::Playing)
        dt = std::min(Time::realDeltaTime, MAX_DELTA_SECONDS) * Time::timeScale;
    else if (stepRequested)
        dt = STEP_SECONDS * Time::timeScale;
    stepRequested = false;
    Time::AdvanceGameClock(dt);
    if (dt <= 0.0f) return 0.0f;

    // Cada GameObject actualiza sus componentes (de momento solo el Rotator hace algo). Los objetos que
    // se mueven cambian su AABB de mundo: el octree se reconstruye ya (antes del render de este frame)
    // para que culling y picking los encuentren donde estan.
    scene.Update(Time::deltaTime);
    scene.RebuildOctree();
    return dt;
}
