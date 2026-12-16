#pragma once
#include <deque>

// Limite de FPS, vsync e historial de la duracion de los frames (grafica de Configuration).
// El reloj en si es la clase Time: EndFrame lo avanza.
class FrameTiming
{
public:
    static constexpr size_t HISTORY = 200;   // frames que se guardan para la grafica de Configuration

    int fpsCap = 60;    // 0 = sin limite
    bool vsync = true;

    // Llamar una vez antes del bucle principal (despues de Time::Init).
    void Init();

    // Llamar al final de cada frame (antes del swap): si va mas rapido que fpsCap espera lo que falta,
    // avanza el reloj real (Time::UpdateRealClock) y guarda la duracion del frame en el historial.
    void EndFrame();

    // Aplica vsync al contexto de OpenGL actual.
    void ApplyVsync() const;

    const std::deque<float>& FrameTimesMs() const { return frameTimes; }

private:
    std::deque<float> frameTimes;   // ms
};
