#include "TimeManager.h"

#include <SDL3/SDL.h>

// Segundos entre dos lecturas del contador de alta precision de SDL.
static float TicksToSeconds(uint64_t from, uint64_t to)
{
    return (float)((double)(to - from) / (double)SDL_GetPerformanceFrequency());
}

void Time::Init()
{
    startTick = SDL_GetPerformanceCounter();
    lastFrameTick = startTick;
}

void Time::UpdateRealClock()
{
    const uint64_t now = SDL_GetPerformanceCounter();
    realDeltaTime = TicksToSeconds(lastFrameTick, now);
    realtimeSinceStartup = TicksToSeconds(startTick, now);
    lastFrameTick = now;
}

float Time::SecondsSinceLastFrame()
{
    return TicksToSeconds(lastFrameTick, SDL_GetPerformanceCounter());
}

void Time::StartGameClock()
{
    frameCount = 0;
    time = 0.0f;
    deltaTime = 0.0f;
}

void Time::AdvanceGameClock(float dt)
{
    ++frameCount;
    deltaTime = dt;
    time += dt;
}
