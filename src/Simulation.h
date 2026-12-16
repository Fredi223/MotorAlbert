#pragma once
#include <string>

class Scene;

// Play / Pause / Stop de la escena.
//
// Play guarda la escena en memoria (el mismo JSON que un .scene, SceneSerializer) y empieza a correr
// el tiempo de juego; Stop restaura ese estado inicial, asi que todo lo que pase durante el Play
// (objetos girados, movidos o borrados) se deshace.
//
// El reloj de juego es Time (time, deltaTime, timeScale, frameCount): Simulation lo pone a 0 al pulsar
// Play y lo avanza en Tick. Solo corre en Play, multiplicado por Time::timeScale; en Pause se para
// (deltaTime = 0). Step avanza un unico frame estando en pausa.
class Simulation
{
public:
    enum class State { Stopped, Playing, Paused };

    State GetState() const { return state; }
    bool IsStopped() const { return state == State::Stopped; }

    // Parado: guarda la escena y empieza. En pausa: continua.
    void Play(const Scene& scene);
    void Pause();
    // Restaura la escena guardada al pulsar Play. false si no se pudo (la escena se queda como esta).
    bool Stop(Scene& scene);
    // En pausa: el siguiente Tick avanza un frame (de STEP_SECONDS).
    void Step() { stepRequested = true; }

    // Llamar una vez por frame, despues de que el reloj real tenga la duracion del frame anterior
    // (Time::realDeltaTime). Avanza el reloj de juego y actualiza la escena si toca. Devuelve el delta
    // de juego aplicado (0 si no ha avanzado).
    float Tick(Scene& scene);

    static constexpr float STEP_SECONDS = 1.0f / 60.0f;
    static constexpr float MAX_DELTA_SECONDS = 0.1f;   // un frame muy largo (cargar algo) no da un salto enorme

private:
    State state = State::Stopped;
    std::string savedScene;   // JSON de la escena al pulsar Play
    bool stepRequested = false;
};
