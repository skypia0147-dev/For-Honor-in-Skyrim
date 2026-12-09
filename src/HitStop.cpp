#include "HitStop.h"

#include "Settings.h"

#include <chrono>

namespace FHIS::HitStop {
    namespace {
        using Clock = std::chrono::steady_clock;

        bool              g_active = false;
        float             g_prior = 1.0F;    // the multiplier found when the stop began
        float             g_applied = 1.0F;  // what we set
        Clock::time_point g_began;           // wall clock: the stop's length is real time
        float             g_seconds = 0.0F;

        // Something else set the multiplier since we did: it is theirs now.
        bool Taken() { return std::fabs(RE::BSTimer::QGlobalTimeMultiplierTarget() - g_applied) >= 0.0001F; }

        void Set(float a_value)
        {
            g_applied = a_value;
            if (auto* timer = RE::BSTimer::GetSingleton()) timer->SetGlobalTimeMultiplier(a_value, false);
        }

        float Elapsed() { return std::chrono::duration<float>(Clock::now() - g_began).count(); }
    }

    bool Active() { return g_active; }

    void Start()
    {
        const auto& s = Settings::Get();
        if (!s.hitStop || s.hitStopSeconds <= 0.0F || !RE::BSTimer::GetSingleton()) return;
        if (!g_active || Taken()) {
            g_prior = RE::BSTimer::QGlobalTimeMultiplierTarget();
            // Already slowed past our factor by something else (a slow time shout): leave it.
            if (g_prior <= s.hitStopFactor) return;
            g_active = true;
            Set(s.hitStopFactor);
        }
        g_began = Clock::now();
        g_seconds = s.hitStopSeconds;
        logger::debug("[HitStop] {} for {} s (was {})", s.hitStopFactor, s.hitStopSeconds, g_prior);
    }

    void Stop()
    {
        if (!g_active) return;
        g_active = false;
        const bool ours = !Taken();
        if (ours) Set(g_prior);
        logger::debug("[HitStop] ended after {:.3f} s of real time{}", Elapsed(), ours ? "" : " (the multiplier was taken over)");
    }

    void Update(float)
    {
        if (!g_active) return;
        if (Taken()) {  // not ours any more
            g_active = false;
            return;
        }
        // The length is wall-clock time. The update's delta is game time, which the stop itself
        // slows: counted in it, 0.12 s at a factor of 0.05 is 2.4 s. The first version divided
        // the delta by the multiplier it read back, and the stop felt far longer than set (user
        // report 2026-11-27; the cause was not measured, the clock does not depend on it).
        if (Elapsed() >= g_seconds) Stop();
    }

    void Reset() { Stop(); }
}
