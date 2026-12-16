#include "FrameTiming.h"

#include <cmath>
#include <SDL3/SDL.h>

#include "Logger.h"
#include "TimeManager.h"

void FrameTiming::Init()
{
    frameTimes.assign(HISTORY, 0.0f);
}

void FrameTiming::ApplyVsync() const
{
    if (!SDL_GL_SetSwapInterval(vsync ? 1 : 0))
        Console::LogError("Error configurando Swap Interval: %s", SDL_GetError());
}

void FrameTiming::EndFrame()
{
    if (fpsCap > 0) {
        const float targetMs = 1000.0f / (float)fpsCap;
        const float elapsedMs = Time::SecondsSinceLastFrame() * 1000.0f;
        if (elapsedMs < targetMs)
            SDL_Delay((Uint32)std::ceil(targetMs - elapsedMs));
    }

    Time::UpdateRealClock();
    frameTimes.push_back(Time::realDeltaTime * 1000.0f);
    if (frameTimes.size() > HISTORY) frameTimes.pop_front();
}
