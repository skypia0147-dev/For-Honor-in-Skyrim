#include "Events.h"

#include "BladeAndBlunt.h"
#include "DodgeSystem.h"
#include "FollowUpLock.h"
#include "Forms.h"
#include "HitResponses.h"
#include "HitStop.h"
#include "Macros.h"
#include "ParrySystem.h"
#include "StrikeSound.h"

#include <mutex>

namespace FHIS::Events {
    namespace {
        // Everything heard is queued and run from the player's update: the sinks may be called
        // from any thread, the systems keep their state for the main thread alone.
        enum class What : std::uint8_t { kParry, kCounter, kStop, kAttackStop, kDodge, kPreHitFrame, kHitFrame, kMacro, kHit, kEffect };
        struct Heard {
            What              what;
            RE::ActorHandle   actor;    // the sender; kHit, kEffect: the target
            RE::ActorHandle   other;    // kHit: the attacker; kEffect: the caster
            RE::BSFixedString payload;  // kMacro (a counted reference: no text is copied)
            RE::FormID        form = 0; // kEffect: the effect's local id
            bool              blocked = false, projectile = false;
            bool              immune = false;  // kHit: BladeAndBlunt::IsImmune as the hit landed
        };
        std::mutex         g_mutex;
        std::vector<Heard> g_heard;
        constexpr std::size_t kLimit = 1024;

        void Push(Heard&& a_heard)
        {
            std::lock_guard lock(g_mutex);
            if (g_heard.size() < kLimit) g_heard.push_back(std::move(a_heard));
        }

        void Drain()
        {
            std::vector<Heard> arrived;
            {
                std::lock_guard lock(g_mutex);
                if (g_heard.empty()) return;
                arrived.swap(g_heard);
            }
            for (const auto& h : arrived) {
                const auto actor = h.actor.get();
                if (!actor) continue;
                const auto other = h.other.get();
                switch (h.what) {
                case What::kParry: ParrySystem::OnWindowOpen(actor.get(), ParrySystem::Window::kParry); break;
                case What::kCounter: ParrySystem::OnWindowOpen(actor.get(), ParrySystem::Window::kCounter); break;
                case What::kStop: ParrySystem::OnWindowClose(actor.get()); break;
                case What::kAttackStop:
                    ParrySystem::OnWindowClose(actor.get());
                    if (actor->IsPlayerRef()) FollowUpLock::OnAttackStop();
                    break;
                case What::kDodge: DodgeSystem::OnDodge(actor.get()); break;
                case What::kPreHitFrame:
                    if (actor->IsPlayerRef()) FollowUpLock::OnPreHitFrame();
                    break;
                case What::kHitFrame:
                    DodgeSystem::OnHitFrame(actor.get());
                    if (actor->IsPlayerRef()) FollowUpLock::OnHitFrame();
                    break;
                case What::kMacro: Macros::Run(actor.get(), h.payload); break;
                case What::kHit:
                    if (h.blocked && !h.projectile) ParrySystem::OnBlockedHit(actor.get(), other.get());
                    HitResponses::OnHit(other.get(), actor.get(), h.blocked, h.projectile, h.immune);
                    break;
                case What::kEffect: HitResponses::OnEffectApplied(other.get(), actor.get(), h.form); break;
                }
            }
        }

        // ---- animation events -------------------------------------------------------------
        struct Names {
            RE::BSFixedString parryStart{ "ParryStart" };
            RE::BSFixedString parryStart2{ "ParryStart2" };
            RE::BSFixedString parryStop{ "ParryStop" };
            RE::BSFixedString attackStop{ "attackStop" };
            RE::BSFixedString dodge{ "FH_Dodge" };
            RE::BSFixedString hitFrame{ "HitFrame" };
            RE::BSFixedString preHitFrame{ "preHitFrame" };
            RE::BSFixedString payloadEvent{ "PIE" };
            RE::BSFixedString shieldHit{ "Shield_Hit" };
            RE::BSFixedString fistHit{ "Fist_Hit" };
        };
        const Names& GetNames()
        {
            static const Names names;  // built once (safety rule 3)
            return names;
        }

        void OnAnimationEvent(const RE::BSAnimationGraphEvent* a_event)
        {
            if (!a_event || !a_event->holder || !Forms::Available()) return;
            const auto& n = GetNames();
            const auto& tag = a_event->tag;
            // BSFixedString compares by pointer: no string work here.
            if (tag == n.shieldHit || tag == n.fistHit) {
                auto* striker = const_cast<RE::TESObjectREFR*>(a_event->holder)->As<RE::Actor>();
                if (striker)
                    StrikeSound::Arm(striker, tag == n.shieldHit ? StrikeSound::Striker::kShield : StrikeSound::Striker::kBody);
                return;
            }
            What what;
            if (tag == n.payloadEvent)
                what = What::kMacro;
            else if (tag == n.parryStart)
                what = What::kParry;
            else if (tag == n.parryStart2)
                what = What::kCounter;
            else if (tag == n.parryStop)
                what = What::kStop;
            else if (tag == n.attackStop)
                what = What::kAttackStop;
            else if (tag == n.dodge)
                what = What::kDodge;
            else if (tag == n.hitFrame)
                what = What::kHitFrame;
            else if (tag == n.preHitFrame)
                what = What::kPreHitFrame;
            else
                return;
            auto* actor = const_cast<RE::TESObjectREFR*>(a_event->holder)->As<RE::Actor>();
            if (!actor) return;
            // Not queued: the engine makes the hit while it handles the HitFrame, right after this.
            if (what == What::kHitFrame)
                StrikeSound::OnHitFrame(actor);
            else if (what == What::kPreHitFrame)
                StrikeSound::OnPreHitFrame(actor);
            else if (what == What::kAttackStop)
                StrikeSound::OnAttackStop(actor);
            Heard h{ what, actor->GetHandle() };
            if (what == What::kMacro) {
                if (a_event->payload.empty()) return;
                h.payload = a_event->payload;
            }
            Push(std::move(h));
        }

        template <std::size_t Tag>
        struct AnimationSinkHook {
            static RE::BSEventNotifyControl thunk(RE::BSTEventSink<RE::BSAnimationGraphEvent>* a_this,
                const RE::BSAnimationGraphEvent* a_event, RE::BSTEventSource<RE::BSAnimationGraphEvent>* a_source)
            {
                OnAnimationEvent(a_event);
                return func(a_this, a_event, a_source);
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        // ---- player update ----------------------------------------------------------------
        struct PlayerUpdateHook {
            static void thunk(RE::PlayerCharacter* a_player, float a_delta)
            {
                func(a_player, a_delta);
                if (!Forms::Available() || !std::isfinite(a_delta) || a_delta < 0.0F) return;
                const float delta = (std::min)(a_delta, 1.0F);
                Drain();
                ParrySystem::Update(delta);
                HitResponses::Update(delta);
                FollowUpLock::Update(delta);
                DodgeSystem::Update(delta);
                Macros::Update(delta);
                HitStop::Update();
                StrikeSound::Update(delta);
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        // ---- physical hit -----------------------------------------------------------------
        bool g_hitHook = false;
        constexpr bool IsProjectile(RE::FormType a_type)
        {
            return a_type >= RE::FormType::ProjectileMissile && a_type <= RE::FormType::ProjectileBarrier;
        }
        struct HitHook {
            static void thunk(RE::Actor* a_victim, RE::HitData& a_hit)
            {
                if (a_victim && ParrySystem::IsGuarded(a_victim)) {
                    a_hit.totalDamage = 0.0F;
                    a_hit.physicalDamage = 0.0F;
                    a_hit.targetedLimbDamage = 0.0F;
                    a_hit.stagger = 0.0F;
                    a_hit.pushBack = 0.0F;
                } else if (a_hit.stagger > 0.0F) {
                    // A projectile never takes an armed swing (HitResponses::OnHit).
                    const auto source = a_hit.sourceRef.get();
                    const auto attacker = a_hit.aggressor.get();
                    if (!(source && IsProjectile(source->GetFormType())) &&
                        HitResponses::ReplacesWeaponStagger(attacker.get(), a_victim)) {
                        logger::debug("[Hit] {:08X} -> {:08X}: weapon stagger {:.2f} left out for ours",
                            attacker->GetFormID(), a_victim->GetFormID(), a_hit.stagger);
                        a_hit.stagger = 0.0F;
                    }
                }
                func(a_victim, a_hit);
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        // ---- script events ----------------------------------------------------------------
        class HitSink final : public RE::BSTEventSink<RE::TESHitEvent> {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                if (!a_event || !Forms::Available()) return RE::BSEventNotifyControl::kContinue;
                auto* target = a_event->target ? a_event->target->As<RE::Actor>() : nullptr;
                auto* attacker = a_event->cause ? a_event->cause->As<RE::Actor>() : nullptr;
                if (!target) return RE::BSEventNotifyControl::kContinue;
                // Weapon hits only (fists are a weapon record): a spell's own hit event is not one.
                const auto* source = RE::TESForm::LookupByID(a_event->source);
                if (!source || !source->Is(RE::FormType::Weapon)) return RE::BSEventNotifyControl::kContinue;
                Heard h{ What::kHit, target->GetHandle() };
                if (attacker) h.other = attacker->GetHandle();
                h.projectile = a_event->projectile != 0;
                h.blocked = a_event->flags.any(RE::TESHitEvent::Flag::kHitBlocked);
                h.immune = BladeAndBlunt::IsImmune(target);
                Push(std::move(h));
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        HitSink g_hitSink;

        // The two effects whose landing opens the follow-up (HitResponses). Their full FormIDs,
        // looked up once at kDataLoaded.
        RE::FormID g_floored = 0, g_footStamp = 0;
        class EffectSink final : public RE::BSTEventSink<RE::TESMagicEffectApplyEvent> {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event,
                RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
            {
                if (!a_event || !a_event->magicEffect) return RE::BSEventNotifyControl::kContinue;
                const bool floored = a_event->magicEffect == g_floored, foot = a_event->magicEffect == g_footStamp;
                if (!floored && !foot) return RE::BSEventNotifyControl::kContinue;
                auto* target = a_event->target ? a_event->target->As<RE::Actor>() : nullptr;
                auto* caster = a_event->caster ? a_event->caster->As<RE::Actor>() : nullptr;
                if (!target || !caster) return RE::BSEventNotifyControl::kContinue;
                Heard h{ What::kEffect, target->GetHandle() };
                h.other = caster->GetHandle();
                h.form = floored ? 0x806 : 0x862;
                Push(std::move(h));
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        EffectSink g_effectSink;
    }

    void InstallAnimationHooks()
    {
        REL::Relocation<std::uintptr_t> player{ RE::VTABLE_PlayerCharacter[2] };
        AnimationSinkHook<0>::func = player.write_vfunc(0x1, AnimationSinkHook<0>::thunk);
        REL::Relocation<std::uintptr_t> character{ RE::VTABLE_Character[2] };
        AnimationSinkHook<1>::func = character.write_vfunc(0x1, AnimationSinkHook<1>::thunk);
        logger::info("animation event hooks installed (player, characters)");
    }

    void InstallUpdateHook()
    {
        REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
        PlayerUpdateHook::func = vtbl.write_vfunc(0xAD, PlayerUpdateHook::thunk);
        logger::info("player update hook installed");
    }

    bool HitHookInstalled() { return g_hitHook; }

    void InstallHitHook()
    {
        // The call is found by what it calls, not by an offset: the engine's hit handler
        // (Address Library 37673 SE / 38627 AE) is searched for the one call to the function that
        // applies a HitData to its target (37633 / 38586). Both are Address Library IDs, so this
        // holds on every runtime the library covers, 1.7.x included, where the offset inside the
        // handler (0x3C0 on 1.5.97, 0x4A8 on 1.6.3xx) is not known.
        const auto                      version = REL::Module::get().version();
        REL::Relocation<std::uintptr_t> handler{ RELOCATION_ID(37673, 38627) };
        REL::Relocation<std::uintptr_t> applyHit{ RELOCATION_ID(37633, 38586) };
        const auto                      begin = handler.address();
        const auto                      target = applyHit.address();
        constexpr std::size_t           kSearch = 0x800;  // the handler is shorter than this on every known build
        std::uintptr_t                  site = 0;
        std::size_t                     found = 0;
        for (std::size_t i = 0; i + 5 <= kSearch; ++i) {
            const auto* at = reinterpret_cast<const std::uint8_t*>(begin + i);
            if (*at != 0xE8) continue;
            std::int32_t rel = 0;
            std::memcpy(&rel, at + 1, sizeof(rel));
            if (begin + i + 5 + rel != target) continue;
            if (found++ == 0) site = begin + i;
        }
        if (found != 1) {
            logger::warn("hit hook not installed: {} calls to the hit function found in the handler on runtime {}; "
                         "the player's parry uses the perks, an NPC's parry does not cancel damage",
                found, version.string());
            return;
        }
        SKSE::AllocTrampoline(14);
        HitHook::func = SKSE::GetTrampoline().write_call<5>(site, HitHook::thunk);
        g_hitHook = true;
        logger::info("hit hook installed at handler+0x{:X} (runtime {})", site - begin, version.string());
    }

    void RegisterSinks()
    {
        if (auto* effect = Forms::Get<RE::EffectSetting>(0x806)) g_floored = effect->GetFormID();
        if (auto* effect = Forms::Get<RE::EffectSetting>(0x862)) g_footStamp = effect->GetFormID();
        if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
            holder->AddEventSink<RE::TESHitEvent>(&g_hitSink);
            holder->AddEventSink<RE::TESMagicEffectApplyEvent>(&g_effectSink);
            logger::info("hit and effect event sinks registered");
        }
    }

    void Reset()
    {
        std::lock_guard lock(g_mutex);
        g_heard.clear();
    }
}
