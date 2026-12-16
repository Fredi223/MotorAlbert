#pragma once
#include <cstdint>

// Clase Time (archivo TimeManager.h: un "Time.h" taparia el <time.h> de la libreria estandar en Windows).
// Relojes del motor, con los nombres de la API Time de Unity (diapositiva Time Management).
// Son estaticos para poder leerlos desde cualquier sistema: Time::deltaTime, Time::time...
//
// - Reloj real: no se para nunca; cuenta desde que arranca el programa. Lo avanza FrameTiming al
//   final de cada frame (UpdateRealClock).
// - Reloj de juego: solo avanza en Play y va multiplicado por timeScale. En Pause se para y deltaTime
//   vale 0. Lo avanza Simulation (StartGameClock al pulsar Play, AdvanceGameClock cada frame).
class Time
{
public:
    // --- Reloj de juego ---
    static inline uint64_t frameCount = 0;   // frames dibujados desde el Play (tambien los de pausa)
    static inline float time = 0.0f;          // segundos de juego desde el Play
    static inline float timeScale = 1.0f;     // 1 = tiempo real, 0.5 = camara lenta, 2 = doble de rapido
    static inline float deltaTime = 0.0f;     // segundos de juego del ultimo frame (0 si parado o en pausa)

    // --- Reloj real ---
    static inline float realtimeSinceStartup = 0.0f;   // segundos desde que arranco el programa
    static inline float realDeltaTime = 0.0f;          // duracion real del ultimo frame, en segundos

    // Limites seguros de timeScale (los aplica el editor).
    static constexpr float MIN_TIME_SCALE = 0.0f;
    static constexpr float MAX_TIME_SCALE = 10.0f;

    // Llamar una vez al arrancar, antes del bucle principal.
    static void Init();
    // Llamar al final de cada frame: mide cuanto ha durado y avanza el reloj real.
    static void UpdateRealClock();
    // Segundos reales desde el final del frame anterior (FrameTiming lo usa para el limite de FPS).
    static float SecondsSinceLastFrame();

    // Play desde Stop: el reloj de juego vuelve a 0.
    static void StartGameClock();
    // Un frame del reloj de juego: dt ya escalado (0 en pausa).
    static void AdvanceGameClock(float dt);

private:
    static inline uint64_t startTick = 0;
    static inline uint64_t lastFrameTick = 0;
};
