#include "StrikeSound.h"

#include <mutex>

namespace FHIS::StrikeSound {
    namespace {
        constexpr float kShieldWait = 0.6F;     // the annotation sits 0.03-0.17 s before the clip's HitFrame
        constexpr float kBodyWait = 0.45F;      // 0.1 s before Precision starts, often without a HitFrame after it
        constexpr float kStrikeSeconds = 0.4F;  // from the HitFrame: a Precision hit may come later

        struct Mark {
            RE::FormID id = 0;  // the actor
            Striker    striker = Striker::kShield;
            float      left = 0.0F;
            bool       striking = false;  // its HitFrame came
        };
        std::mutex        g_mutex;
        std::vector<Mark> g_marks;

        void EraseIf(RE::Actor* a_actor, bool a_strikingOnly)
        {
            const auto      id = a_actor->GetFormID();
            std::lock_guard lock(g_mutex);
            std::erase_if(g_marks, [&](const Mark& m) { return m.id == id && (m.striking || !a_strikingOnly); });
        }

        std::optional<Striker> Marked(RE::FormID a_id)
        {
            std::lock_guard lock(g_mutex);
            const auto      it = std::find_if(g_marks.begin(), g_marks.end(), [&](const Mark& m) { return m.id == a_id; });
            return it == g_marks.end() ? std::nullopt : std::optional(it->striker);
        }

        // The part of the engine's event read here: its first member is the hit (1.5.97 and 1.6.1170 alike).
        struct CombatImpact {
            RE::HitData* hit;
        };

        struct ImpactHook {
            static RE::BSEventNotifyControl thunk(void* a_this, const CombatImpact* a_event, void* a_source)
            {
                auto* hit = a_event ? a_event->hit : nullptr;
                if (!hit || !hit->weapon) return func(a_this, a_event, a_source);
                const auto attacker = hit->aggressor.get();
                const auto striker = attacker ? Marked(attacker->GetFormID()) : std::nullopt;
                if (!striker) return func(a_this, a_event, a_source);
                const bool shieldStrike = *striker == Striker::kShield;
                if (shieldStrike) {
                    const auto* held = attacker->GetEquippedObject(true);
                    const auto* shield = held ? held->As<RE::TESObjectARMO>() : nullptr;
                    if (!shield || !shield->blockBashImpactDataSet) {
                        logger::debug("[StrikeSound] {:08X}: no shield impact set, the weapon's sound stays", attacker->GetFormID());
                        return func(a_this, a_event, a_source);
                    }
                }
                logger::debug("[StrikeSound] {:08X} -> {:08X}: {} instead of weapon {:08X}", attacker->GetFormID(),
                    hit->target.get() ? hit->target.get()->GetFormID() : 0, shieldStrike ? "shield" : "body", hit->weapon->GetFormID());
                auto* const weapon = std::exchange(hit->weapon, nullptr);
                const auto  flags = hit->flags;
                // Without a weapon the engine takes the shield's set for a bash, and the race's unarmed set for any other hit.
                if (shieldStrike)
                    hit->flags.set(RE::HitData::Flag::kBash);
                else
                    hit->flags.reset(RE::HitData::Flag::kBash);
                const auto result = func(a_this, a_event, a_source);
                hit->flags = flags;
                hit->weapon = weapon;
                return result;
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };
    }

    void Arm(RE::Actor* a_actor, Striker a_striker)
    {
        const auto id = a_actor->GetFormID();
        const bool shieldStrike = a_striker == Striker::kShield;
        logger::debug("[StrikeSound] {:08X}: the next strike is the {}", id, shieldStrike ? "shield's" : "body's");
        std::lock_guard lock(g_mutex);
        std::erase_if(g_marks, [&](const Mark& m) { return m.id == id; });
        g_marks.push_back({ id, a_striker, shieldStrike ? kShieldWait : kBodyWait, false });
    }

    void OnPreHitFrame(RE::Actor* a_actor) { EraseIf(a_actor, true); }

    void OnHitFrame(RE::Actor* a_actor)
    {
        const auto      id = a_actor->GetFormID();
        std::lock_guard lock(g_mutex);
        const auto      it = std::find_if(g_marks.begin(), g_marks.end(), [&](const Mark& m) { return m.id == id; });
        if (it == g_marks.end()) return;
        if (it->striking) {
            g_marks.erase(it);  // a second strike without its own annotation is the weapon's
            return;
        }
        it->striking = true;
        it->left = kStrikeSeconds;
    }

    void OnAttackStop(RE::Actor* a_actor) { EraseIf(a_actor, false); }

    void InstallHook()
    {
        REL::Relocation<std::uintptr_t> sink{ RE::VTABLE_BGSImpactManager[1] };
        ImpactHook::func = sink.write_vfunc(0x1, ImpactHook::thunk);
        logger::info("strike sound hook installed");
    }

    void Update(float a_delta)
    {
        std::lock_guard lock(g_mutex);
        std::erase_if(g_marks, [&](Mark& m) { return (m.left -= a_delta) <= 0.0F; });
    }

    void Reset()
    {
        std::lock_guard lock(g_mutex);
        g_marks.clear();
    }
}
