#include "ParrySystem.h"

#include "Events.h"
#include "Forms.h"
#include "HitResponses.h"
#include "HitStop.h"

namespace FHIS::ParrySystem {
    namespace {
        // One actor the system has changed something on.
        struct State {
            RE::ActorHandle handle;
            RE::FormID      id = 0;
            Window          window = Window::kClosed;
            bool            guarded = false;       // the hit hook cancels damage and stagger
            bool            immunitySpell = false; // ability 0x802 is on the actor (ours)
            bool            resistPerk = false;    // perk 0x819 is on the player (ours; only without the hit hook)
            // The timeline after a parried hit; `clock` < 0: none.
            float clock = -1.0F;
            bool  counter = false;       // the parry was a ParryStart2
            RE::ActorHandle aggressor;   // whose hit was parried
            bool  ripostePending = false;
            bool  damageSpell = false;   // ability 0x805 is on the actor (ours)
            bool  protectionEnded = false;
            int   staminaTicks = 0;
            float staminaTimer = 0.0F;
        };
        std::vector<State> g_states;  // main thread

        const RE::BSFixedString& IsBlockingVar()
        {
            static const RE::BSFixedString name("isBlocking");
            return name;
        }
        const RE::BSFixedString& ParryHitVar()
        {
            static const RE::BSFixedString name(Forms::kVar_ParryHit);
            return name;
        }
        const RE::BSFixedString& RecoilEvent()
        {
            static const RE::BSFixedString name("recoilStart");
            return name;
        }
        const RE::BSFixedString& RiposteEvent()
        {
            static const RE::BSFixedString name("attackPowerStartInPlace");
            return name;
        }

        // The parry's sparks (user request 2026-12-09): the vanilla metal spark impact, which Seriously Improved
        // Sparks and the like replace, at the middle of what blocked - the shield when the left hand holds one, the
        // weapon otherwise (a fist: the hand). Left in the world, not on the node: the sparks stay where the blow
        // landed while the parrier moves on into the riposte. Sprayed away from the parrier, at the attacker (user
        // request 2026-12-09): every emitter of the spark model throws along its local +Z (declination 0, no node
        // rotation - Seriously Improved Sparks' MPSMetalSparkImpact.nif read 2026-12-09), so the spawn rotation's Z
        // axis is the flat direction from the parrier to the attacker, or the parrier's facing without an attacker.
        void Sparks(RE::Actor* a_actor, RE::Actor* a_aggressor)
        {
            static const RE::BSFixedString kWeapon("WEAPON");
            static const RE::BSFixedString kShield("SHIELD");
            static constexpr const char* kModel = "Effects\\ImpactEffects\\FXMetalSparkImpact01.nif";
            auto* left = a_actor->GetEquippedObject(true);
            const bool shield = left && left->IsArmor() && left->As<RE::TESObjectARMO>()->IsShield();
            auto* node = a_actor->GetNodeByName(shield ? kShield : kWeapon);
            auto* cell = a_actor->GetParentCell();
            if (!node || !cell) return;
            // The node is where the item is held; its bound's centre is the middle of the blade or the shield.
            const auto& bound = node->worldBound;
            const RE::NiPoint3 at = bound.radius > 0.0F ? bound.center : node->world.translate;
            RE::NiPoint3 spray;
            if (a_aggressor) spray = a_aggressor->GetPosition() - a_actor->GetPosition();
            spray.z = 0.0F;
            if (spray.Unitize() < 1.0F) {
                const float heading = a_actor->GetAngleZ();
                spray = { std::sin(heading), std::cos(heading), 0.0F };
            }
            // Columns are the model's axes in the world: Z = the spray, X = flat and square to it, Y = Z x X.
            const RE::NiPoint3 up{ 0.0F, 0.0F, 1.0F };
            const RE::NiPoint3 x = up.UnitCross(spray);
            const RE::NiPoint3 y = spray.Cross(x);
            RE::NiMatrix3 rotation;
            const RE::NiPoint3* axes[3] = { &x, &y, &spray };
            for (int c = 0; c < 3; ++c) {
                rotation.entry[0][c] = axes[c]->x;
                rotation.entry[1][c] = axes[c]->y;
                rotation.entry[2][c] = axes[c]->z;
            }
            RE::BSTempEffectParticle::Spawn(cell, 1.0F, kModel, rotation, at, 1.0F, 7, nullptr);
            logger::debug("[Parry] {:08X} sparks at the {} ({:.0f}, {:.0f}, {:.0f}) toward ({:.2f}, {:.2f})",
                a_actor->GetFormID(), shield ? "shield" : "weapon", at.x, at.y, at.z, spray.x, spray.y);
        }

        State* Find(RE::FormID a_id)
        {
            for (auto& s : g_states)
                if (s.id == a_id) return &s;
            return nullptr;
        }
        State& FindOrAdd(RE::Actor* a_actor)
        {
            if (auto* s = Find(a_actor->GetFormID())) return *s;
            g_states.push_back({ a_actor->GetHandle(), a_actor->GetFormID() });
            return g_states.back();
        }

        void EndGuard(RE::Actor* a_actor, State& a_state)
        {
            a_state.guarded = false;
            if (std::exchange(a_state.immunitySpell, false))
                if (auto* spell = Forms::Get<RE::SpellItem>(Forms::kSpell_DamageImmunity)) a_actor->RemoveSpell(spell);
            if (std::exchange(a_state.resistPerk, false))
                if (auto* perk = Forms::Get<RE::BGSPerk>(Forms::kPerk_StaggerResistance)) a_actor->RemovePerk(perk);
        }
        void EndDamage(RE::Actor* a_actor, State& a_state)
        {
            if (std::exchange(a_state.damageSpell, false))
                if (auto* spell = Forms::Get<RE::SpellItem>(Forms::kSpell_ParryAttackDamage)) a_actor->RemoveSpell(spell);
        }
        // Everything put back on a_actor (checklist 6-2). The state can be dropped afterwards.
        void Restore(RE::Actor* a_actor, State& a_state)
        {
            if (a_state.window != Window::kClosed) a_actor->SetGraphVariableBool(IsBlockingVar(), false);
            a_state.window = Window::kClosed;
            EndGuard(a_actor, a_state);
            EndDamage(a_actor, a_state);
            if (a_state.clock >= 0.0F) a_actor->SetGraphVariableInt(ParryHitVar(), 0);
            a_state.clock = -1.0F;
            a_state.ripostePending = false;
            a_state.staminaTicks = 0;
        }
        bool Idle(const State& a_state)
        {
            return a_state.window == Window::kClosed && a_state.clock < 0.0F && !a_state.guarded &&
                   !a_state.immunitySpell && !a_state.damageSpell && !a_state.resistPerk;
        }
    }

    Window Current(const RE::Actor* a_actor)
    {
        const auto* s = a_actor ? Find(a_actor->GetFormID()) : nullptr;
        return s ? s->window : Window::kClosed;
    }

    bool IsGuarded(const RE::Actor* a_actor)
    {
        const auto* s = a_actor ? Find(a_actor->GetFormID()) : nullptr;
        return s && s->guarded;
    }

    RE::ActorHandle Parried(const RE::Actor* a_actor)
    {
        const auto* s = a_actor ? Find(a_actor->GetFormID()) : nullptr;
        return s && s->clock >= 0.0F ? s->aggressor : RE::ActorHandle{};
    }

    void OnWindowOpen(RE::Actor* a_actor, Window a_kind)
    {
        if (!a_actor || !Forms::Available() || a_actor->IsDead()) return;
        auto& s = FindOrAdd(a_actor);
        s.window = a_kind;
        s.guarded = true;
        a_actor->SetGraphVariableBool(IsBlockingVar(), true);
        if (!s.immunitySpell)
            if (auto* spell = Forms::Get<RE::SpellItem>(Forms::kSpell_DamageImmunity))
                s.immunitySpell = a_actor->AddSpell(spell);
        // Without the hit hook (an unverified runtime) the player keeps the script-era stagger
        // resistance perk; with it the hook cancels damage and stagger for everyone.
        if (!Events::HitHookInstalled() && a_actor->IsPlayerRef() && !s.resistPerk)
            if (auto* perk = Forms::Get<RE::BGSPerk>(Forms::kPerk_StaggerResistance)) {
                a_actor->AddPerk(perk);
                s.resistPerk = true;
            }
        logger::debug("[Parry] {:08X} window open ({})", s.id, a_kind == Window::kCounter ? "counter" : "parry");
    }

    void OnWindowClose(RE::Actor* a_actor)
    {
        auto* s = a_actor ? Find(a_actor->GetFormID()) : nullptr;
        if (!s || s->window == Window::kClosed) return;
        s->window = Window::kClosed;
        a_actor->SetGraphVariableBool(IsBlockingVar(), false);
        // As the script did: the protection ends with the window even while the timeline runs.
        EndGuard(a_actor, *s);
        logger::debug("[Parry] {:08X} window closed", s->id);
    }

    void OnBlockedHit(RE::Actor* a_actor, RE::Actor* a_aggressor)
    {
        auto* s = a_actor ? Find(a_actor->GetFormID()) : nullptr;
        if (!s || s->window == Window::kClosed) return;
        s->counter = s->window == Window::kCounter;
        s->aggressor = a_aggressor ? a_aggressor->GetHandle() : RE::ActorHandle{};
        s->clock = 0.0F;
        s->protectionEnded = false;
        s->ripostePending = !s->counter;
        s->staminaTicks = 3;
        s->staminaTimer = 0.5F;

        a_actor->SetGraphVariableInt(ParryHitVar(), s->counter ? 2 : 1);
        // The parry's sound, played at the parrier. It came through ParryBlockExplosion (0x881: an empty model and
        // this sound), whose 125-unit collision sphere stayed at the parrier for a moment: a paired move started then
        // was refused its placement by the engine (Black Prior's counter, in-game 11-29).
        if (auto* sound = Forms::Get<RE::BGSSoundDescriptorForm>(Forms::kSound_ParryBlock))
            if (auto* audio = RE::BSAudioManager::GetSingleton()) {
                RE::BSSoundHandle handle;
                if (audio->GetSoundHandle(handle, sound)) {
                    handle.SetPosition(a_actor->GetPosition());
                    handle.SetObjectToFollow(a_actor->Get3D());
                    handle.Play();
                }
            }
        Sparks(a_actor, a_aggressor);
        if (a_aggressor) a_aggressor->NotifyAnimationGraph(RecoilEvent());
        if (a_actor->IsPlayerRef()) HitStop::Start();
        if (!s->damageSpell)
            if (auto* spell = Forms::Get<RE::SpellItem>(Forms::kSpell_ParryAttackDamage))
                s->damageSpell = a_actor->AddSpell(spell);
        // A humanoid's hit parried: the power attack is the follow-up for as long as the parry lasts.
        if (Forms::IsHumanoid(a_aggressor)) HitResponses::OpenFollowUp(a_actor, a_aggressor, s->counter ? 1.6F : 1.5F);
        logger::debug("[Parry] {:08X} parried {:08X} ({})", s->id, a_aggressor ? a_aggressor->GetFormID() : 0,
            s->counter ? "counter" : "riposte");
    }

    void Update(float a_delta)
    {
        for (auto it = g_states.begin(); it != g_states.end();) {
            auto& s = *it;
            const auto actor = s.handle.get();
            // Gone (deleted, or its reference reused): its graph and its spells went with it.
            if (!actor || actor->GetFormID() != s.id) {
                it = g_states.erase(it);
                continue;
            }
            if (actor->IsDead() || !actor->Is3DLoaded()) {
                Restore(actor.get(), s);
                it = g_states.erase(it);
                continue;
            }
            if (s.clock >= 0.0F) {
                s.clock += a_delta;
                if (s.staminaTicks > 0) {
                    s.staminaTimer -= a_delta;
                    if (s.staminaTimer <= 0.0F) {
                        actor->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kStamina, 20.0F);
                        --s.staminaTicks;
                        s.staminaTimer += 0.5F;
                    }
                }
                if (s.ripostePending && s.clock >= 0.1F) {
                    s.ripostePending = false;
                    const bool accepted = actor->NotifyAnimationGraph(RiposteEvent());
                    logger::debug("[Parry] {:08X} riposte accepted={}", s.id, accepted);
                }
                const float protection = s.counter ? 1.5F : 1.4F;
                if (!s.protectionEnded && s.clock >= protection) {
                    s.protectionEnded = true;
                    EndDamage(actor.get(), s);
                    // A window opened again since (the riposte's own clip) keeps its guard.
                    if (s.window == Window::kClosed) EndGuard(actor.get(), s);
                }
                if (s.clock >= protection + 0.1F) {
                    actor->SetGraphVariableInt(ParryHitVar(), 0);
                    s.clock = -1.0F;
                }
            }
            if (Idle(s))
                it = g_states.erase(it);
            else
                ++it;
        }
    }

    void Reset()
    {
        for (auto& s : g_states)
            if (const auto actor = s.handle.get(); actor && actor->GetFormID() == s.id) Restore(actor.get(), s);
        g_states.clear();
    }
}
