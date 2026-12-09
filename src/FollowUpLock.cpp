#include "FollowUpLock.h"

#include <numbers>

namespace FHIS::FollowUpLock {
    namespace {
        constexpr float kTurnRate = 12.0F;   // the share of the turn left made per second (about TDM's easing)
        constexpr float kLockLimit = 2.0F;   // seconds: a lock whose HitFrame never comes

        RE::ActorHandle          g_target;          // whom the window is for
        RE::FormID               g_targetId = 0;
        float                    g_window = 0.0F;   // seconds the window is still open
        float                    g_locked = -1.0F;  // seconds locked; negative: not locked

        float Wrap(float a_angle) { return std::remainder(a_angle, 2.0F * std::numbers::pi_v<float>); }

        void Release(const char* a_why)
        {
            if (g_locked >= 0.0F)
                logger::debug("[FollowUpLock] released after {:.2f} s ({})", g_locked, a_why);
            g_locked = -1.0F;
        }

        void Forget()
        {
            g_target = {};
            g_targetId = 0;
            g_window = 0.0F;
        }

        // The target, while it can still be turned to.
        RE::NiPointer<RE::Actor> Target()
        {
            auto target = g_target.get();
            if (!target || target->GetFormID() != g_targetId || target->IsDead() || !target->Is3DLoaded())
                return {};
            return target;
        }

        // Third person with TDM's free camera, or without it: the turn is the body's alone either way, but the free
        // camera keeps looking where it did by turning back the same amount.
        RE::ThirdPersonState* ThirdPerson()
        {
            auto* camera = RE::PlayerCamera::GetSingleton();
            if (!camera || !camera->currentState || camera->currentState->id != RE::CameraStates::kThirdPerson)
                return nullptr;
            return static_cast<RE::ThirdPersonState*>(camera->currentState.get());
        }

        void Turn(RE::PlayerCharacter* a_player, const RE::Actor* a_target, float a_delta)
        {
            auto* third = ThirdPerson();
            if (!third) return;
            const auto from = a_player->GetPosition();
            const auto to = a_target->GetPosition();
            const float dx = to.x - from.x, dy = to.y - from.y;
            if (dx * dx + dy * dy < 1.0F) return;
            // The game's heading: 0 along +Y, turning clockwise.
            const float body = a_player->GetAngleZ();
            const float turn = Wrap(std::atan2(dx, dy) - body) * std::clamp(a_delta * kTurnRate, 0.0F, 1.0F);
            if (std::fabs(turn) < 1e-5F) return;
            a_player->SetHeading(body + turn);
            if (third->freeRotationEnabled && std::isfinite(third->freeRotation.x))
                third->freeRotation.x = Wrap(third->freeRotation.x - turn);
        }
    }

    void NoteTarget(RE::Actor* a_target, float a_seconds)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!a_target || !player || a_seconds <= 0.0F) return;
        if (g_targetId != a_target->GetFormID()) Release("a new window");
        g_target = a_target->GetHandle();
        g_targetId = a_target->GetFormID();
        g_window = (std::max)(g_window, a_seconds);
        logger::debug("[FollowUpLock] window for {:.2f} s on {:08X}", g_window, g_targetId);
    }

    void OnPreHitFrame()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || g_targetId == 0 || g_window <= 0.0F || g_locked >= 0.0F) return;
        if (!player->IsPowerAttacking()) {
            logger::debug("[FollowUpLock] preHitFrame in the window, not a power attack");
            return;
        }
        g_locked = 0.0F;
        logger::debug("[FollowUpLock] locked on {:08X} ({:.2f} s of the window left)", g_targetId, g_window);
    }

    void OnHitFrame() { Release("HitFrame"); }

    void OnAttackStop() { Release("attackStop"); }

    void Update(float a_delta)
    {
        if (g_targetId == 0) return;
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->Is3DLoaded()) return;
        const auto target = Target();
        if (!target) {
            Release("the target is gone");
            Forget();
            return;
        }
        g_window -= a_delta;
        if (g_locked >= 0.0F) {
            g_locked += a_delta;
            if (g_locked > kLockLimit)
                Release("time limit");
            else
                Turn(player, target.get(), a_delta);
        }
        if (g_locked < 0.0F && g_window <= 0.0F) Forget();
    }

    void Reset()
    {
        g_locked = -1.0F;
        Forget();
    }
}
