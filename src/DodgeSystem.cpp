#include "DodgeSystem.h"

#include "Forms.h"
#include "HitStop.h"
#include "Settings.h"

namespace FHIS::DodgeSystem {
    namespace {
        constexpr float kActiveSeconds = 0.5F;

        float           g_active = 0.0F;  // the player's dodge, seconds left
        RE::ActorHandle g_watched;        // the player's combat target at the dodge

        bool IsWatching(const RE::Actor* a_actor)
        {
            if (g_active <= 0.0F || !a_actor) return false;
            const auto watched = g_watched.get();
            return watched && watched.get() == a_actor;
        }
    }

    void OnDodge(RE::Actor* a_actor)
    {
        if (!a_actor || !Forms::Available()) return;
        if (const float cost = Settings::Get().dodgeStaminaCost; cost > 0.0F)
            a_actor->AsActorValueOwner()->DamageActorValue(RE::ActorValue::kStamina, cost);
        if (!a_actor->IsPlayerRef()) return;
        g_active = kActiveSeconds;
        g_watched.reset();
        const auto target = a_actor->GetActorRuntimeData().currentCombatTarget.get();
        if (target && target->IsHostileToActor(a_actor)) g_watched = target->GetHandle();
        logger::debug("[Dodge] player dodge, watching {:08X}", target ? target->GetFormID() : 0);
    }

    void OnHitFrame(RE::Actor* a_source)
    {
        if (!IsWatching(a_source)) return;
        logger::debug("[Dodge] {:08X} swung into the dodge", a_source->GetFormID());
        HitStop::Start();
    }

    void Update(float a_delta)
    {
        if (g_active <= 0.0F) return;
        g_active -= a_delta;
        if (g_active <= 0.0F) g_watched.reset();
    }

    void Reset()
    {
        g_active = 0.0F;
        g_watched.reset();
    }
}
