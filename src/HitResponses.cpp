#include "HitResponses.h"

#include "BladeAndBlunt.h"
#include "FollowUpLock.h"
#include "Forms.h"
#include "ParrySystem.h"
#include "Settings.h"

namespace FHIS::HitResponses {
    namespace {
        // A swing -> the Stagger spell for the target.
        struct Response {
            RE::FormID swing;
            RE::FormID staggerSpell;
            bool       notWhenBlocking = false;
        };
        constexpr Response kResponses[] = {
            { 0x84F, 0x877 },        // HitPushX3
            { 0x850, 0x878 },        // FootStamp
            { 0x83E, 0x874 },        // HitStabOut
            { 0x830, 0x86E },        // ShieldFlip
            { 0x81A, 0x827 },        // KnockDown
            { 0x836, 0x870 },        // HitDown
            { 0x83C, 0x873, true },  // HitStabIn
            { 0x838, 0x871 },        // HitLeft
            { 0x851, 0x879 },        // BodyStamp
            { 0x840, 0x875 },        // HitPush
            { 0x808, 0x82F },        // Parry (the riposte; see OnHit)
            { 0x842, 0x876 },        // HitPushX2
            { 0x834, 0x86F },        // HitUp
            { 0x83A, 0x872 },        // HitRight
        };
        // How long a swing stays armed. The annotation sits 0.0-0.13 s before the clip's HitFrame, but the hit
        // itself comes when the weapon's collision meets the target (Precision), up to its Collision_AttackEnd:
        // mostly 0.1-0.3 s after the annotation. At 0.2 s (the 1.8 effect's taper) the counter clips' own hits
        // came too late and their stagger was lost (user report 2026-11-27: no [Hit] with swing 808 in 13
        // parries). No clip arms two different swings within 0.8 s (tools/annotations_all.py over all 1,869).
        constexpr float kArmedSeconds = 0.5F;
        constexpr float kRememberedSeconds = 1.5F;  // an expired swing is kept this long, for the log only
        constexpr RE::FormID kEffect_Floored = 0x806;    // MA_Ragdoll: humanoids only (its condition)
        constexpr RE::FormID kEffect_FootStamp = 0x862;  // MA_Stagger_FootStamp

        struct Armed {
            RE::FormID id = 0;  // the actor
            RE::FormID swing = 0;
            float      left = 0.0F;
            bool       used = false;      // a hit took it
            bool       reported = false;  // its running out without a hit is in the log
            RE::FormID parrySpell = 0;    // an add-on's parry spell (full FormID), else 0
            RE::FormID target = 0;        // used: the one it staggered
        };
        std::vector<Armed> g_armed;  // main thread

        struct FollowUp {
            RE::ActorHandle handle;
            RE::FormID      id = 0;
            float           left = 0.0F;
            bool            written = false;  // the variable is true in the actor's graph
        };
        std::vector<FollowUp> g_followUps;  // main thread

        // The hit-confirm combo: armed by $OnHit_T, open once a hit lands.
        constexpr float kHitComboArmed = 0.5F, kHitComboOpen = 0.3F;
        struct HitCombo {
            RE::ActorHandle handle;
            RE::FormID      id = 0;
            float           armed = 0.0F;  // > 0: waiting for a hit
            float           open = 0.0F;   // > 0: bFH_HitCombo is true
            bool            written = false;
        };
        std::vector<HitCombo> g_hitCombos;  // main thread

        const RE::BSFixedString& HitComboVar()
        {
            static const RE::BSFixedString name(Forms::kVar_HitCombo);
            return name;
        }

        const RE::BSFixedString& FollowUpVar()
        {
            static const RE::BSFixedString name(Forms::kVar_FollowUp);
            return name;
        }
        const RE::BSFixedString& ParryHitVar()
        {
            static const RE::BSFixedString name(Forms::kVar_ParryHit);
            return name;
        }
    }

    namespace {
        // The stagger of `swing`, cast by a_attacker on a_target. False when the swing has none for this target.
        bool Apply(RE::Actor* a_attacker, RE::Actor* a_target, RE::FormID a_swing, const char* a_how,
            RE::FormID a_parrySpell = 0)
        {
            for (const auto& r : kResponses) {
                if (r.swing != a_swing) continue;
                if (r.notWhenBlocking && a_target->IsBlocking()) return false;
                RE::FormID spellID = r.staggerSpell;
                if (r.swing == kSwingParry) {
                    // The riposte's big stagger only right after a parry; otherwise the plain one.
                    std::int32_t parryHit = 0;
                    a_attacker->GetGraphVariableInt(ParryHitVar(), parryHit);
                    if (parryHit == 0) spellID = Forms::kSpell_StaggerHitPush;
                }
                // An add-on's riposte: its own spell, by full FormID.
                auto* spell = r.swing == kSwingParry && a_parrySpell && spellID != Forms::kSpell_StaggerHitPush
                                  ? RE::TESForm::LookupByID<RE::SpellItem>(a_parrySpell)
                                  : Forms::Get<RE::SpellItem>(spellID);
                if (spell && spell->GetFormID() == a_parrySpell) spellID = a_parrySpell;
                auto* caster = a_attacker->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
                if (!spell || !caster) return false;
                caster->CastSpellImmediate(spell, false, a_target, 1.0F, false, 0.0F, a_attacker);
                BladeAndBlunt::StartImmunity(a_target);
                logger::debug("[Hit] {:08X} -> {:08X}: swing {:03X}, spell {:03X} ({})", a_attacker->GetFormID(),
                    a_target->GetFormID(), r.swing, spellID, a_how);
                return true;
            }
            return false;
        }

        // Whether a_target takes a stagger at all right now.
        bool Takes(RE::Actor* a_target)
        {
            return !a_target->IsDead() && !a_target->AsActorState()->IsBleedingOut() && !a_target->IsGhost() &&
                   !ParrySystem::IsGuarded(a_target);
        }
    }

    void ArmSwing(RE::Actor* a_actor, RE::FormID a_swing, bool a_positional, RE::FormID a_parrySpell)
    {
        if (!a_actor) return;
        const auto id = a_actor->GetFormID();
        if (a_positional) {
            auto target = ParrySystem::Parried(a_actor).get();
            if (!target) target = a_actor->GetActorRuntimeData().currentCombatTarget.get();
            if (target && target.get() != a_actor && Takes(target.get()) && !BladeAndBlunt::IsImmune(target.get())) {
                const auto  d = target->GetPosition() - a_actor->GetPosition();
                const float flat = std::sqrt(d.x * d.x + d.y * d.y);
                const float angle = std::fabs(a_actor->GetHeadingAngle(target->GetPosition(), false));
                const float radii = a_actor->GetBoundRadius() + target->GetBoundRadius();
                const bool  inReach = flat <= a_actor->GetReach() + target->GetBoundRadius() && std::fabs(d.z) <= 100.0F;
                const bool  facing = angle <= Settings::Get().triggerAngle || flat <= radii + 15.0F;
                logger::debug("[Arm] {:08X} swing {:03X} (positional): {:08X} at {:.0f}, {:.0f} deg off, reach {:.0f} -> {}",
                    id, a_swing, target->GetFormID(), flat, angle, a_actor->GetReach(),
                    inReach && facing ? "lands" : "waits for a hit");
                if (inReach && facing && Apply(a_actor, target.get(), a_swing, "in reach", a_parrySpell)) {
                    // Used: a hit event that follows does not stagger a second time.
                    for (auto& a : g_armed)
                        if (a.id == id) {
                            a = { id, a_swing, kArmedSeconds, true, true, a_parrySpell, target->GetFormID() };
                            return;
                        }
                    g_armed.push_back({ id, a_swing, kArmedSeconds, true, true, a_parrySpell, target->GetFormID() });
                    return;
                }
            }
        }
        // Where the one it would hit stands (diagnostics: a swing that runs out without a hit).
        if (const auto target = a_actor->GetActorRuntimeData().currentCombatTarget.get()) {
            const auto  d = target->GetPosition() - a_actor->GetPosition();
            const float flat = std::sqrt(d.x * d.x + d.y * d.y);
            logger::debug("[Arm] {:08X} swing {:03X}: combat target {:08X} at {:.0f} (height {:+.0f}), {:+.0f} deg off; "
                          "reach {:.0f}, radii {:.0f}+{:.0f}; target blocking={} dead={}",
                id, a_swing, target->GetFormID(), flat, d.z, a_actor->GetHeadingAngle(target->GetPosition(), false),
                a_actor->GetReach(), a_actor->GetBoundRadius(), target->GetBoundRadius(), target->IsBlocking(),
                target->IsDead());
        } else {
            logger::debug("[Arm] {:08X} swing {:03X}: no combat target", id, a_swing);
        }
        for (auto& a : g_armed)
            if (a.id == id) {
                a = { id, a_swing, kArmedSeconds, false, false, a_parrySpell };
                return;
            }
        g_armed.push_back({ id, a_swing, kArmedSeconds, false, false, a_parrySpell });
    }

    bool ReplacesWeaponStagger(const RE::Actor* a_attacker, RE::Actor* a_target)
    {
        if (!Forms::Available() || !a_attacker || !a_target || a_attacker == a_target) return false;
        const auto id = a_attacker->GetFormID();
        const auto armed = std::find_if(g_armed.begin(), g_armed.end(), [&](const Armed& a) { return a.id == id; });
        if (armed == g_armed.end() || armed->left <= 0.0F) return false;
        if (armed->used) return armed->target == a_target->GetFormID();
        if (!Takes(a_target) || BladeAndBlunt::IsImmune(a_target)) return false;
        return std::any_of(std::begin(kResponses), std::end(kResponses), [&](const Response& r) {
            return r.swing == armed->swing && !(r.notWhenBlocking && a_target->IsBlocking());
        });
    }

    void ArmHitCombo(RE::Actor* a_actor)
    {
        if (!a_actor) return;
        const auto id = a_actor->GetFormID();
        auto it = std::find_if(g_hitCombos.begin(), g_hitCombos.end(), [&](const HitCombo& h) { return h.id == id; });
        if (it == g_hitCombos.end()) {
            g_hitCombos.push_back({ a_actor->GetHandle(), id });
            it = g_hitCombos.end() - 1;
        }
        it->armed = kHitComboArmed;
        logger::debug("[HitCombo] {:08X} armed for {:.2f} s", id, kHitComboArmed);
    }

    void OpenFollowUp(RE::Actor* a_actor, RE::Actor* a_target, float a_seconds)
    {
        if (!a_actor || a_seconds <= 0.0F) return;
        if (a_actor->IsPlayerRef()) FollowUpLock::NoteTarget(a_target, a_seconds);
        const auto id = a_actor->GetFormID();
        auto it = std::find_if(g_followUps.begin(), g_followUps.end(), [&](const FollowUp& f) { return f.id == id; });
        if (it == g_followUps.end()) {
            g_followUps.push_back({ a_actor->GetHandle(), id });
            it = g_followUps.end() - 1;
        }
        it->left = (std::max)(it->left, a_seconds);
        if (!it->written) it->written = a_actor->SetGraphVariableBool(FollowUpVar(), true);
        logger::debug("[FollowUp] {:08X} open for {:.2f} s (written {})", id, it->left, it->written);
    }

    void OnHit(RE::Actor* a_attacker, RE::Actor* a_target, bool a_blocked, bool a_projectile, bool a_immune)
    {
        if (!Forms::Available() || !a_attacker || !a_target || a_projectile || a_attacker == a_target) return;
        const auto id = a_attacker->GetFormID();
        // The hit-confirm combo: an unblocked hit that a parry did not cancel.
        if (const auto combo = std::find_if(g_hitCombos.begin(), g_hitCombos.end(),
                [&](const HitCombo& h) { return h.id == id && h.armed > 0.0F; });
            combo != g_hitCombos.end() && !a_blocked && !ParrySystem::IsGuarded(a_target) && !a_target->IsDead()) {
            combo->armed = 0.0F;
            combo->open = kHitComboOpen;
            if (!combo->written) combo->written = a_attacker->SetGraphVariableBool(HitComboVar(), true);
            logger::debug("[HitCombo] {:08X} -> {:08X}: open for {:.2f} s (written {})", id, a_target->GetFormID(),
                kHitComboOpen, combo->written);
        }
        const auto armed = std::find_if(g_armed.begin(), g_armed.end(), [&](const Armed& a) { return a.id == id; });
        if (armed == g_armed.end()) return;
        if (armed->left <= 0.0F && !armed->used) {
            logger::debug("[Hit] {:08X} -> {:08X}: swing {:03X} had run out {:.2f} s before the hit", id,
                a_target->GetFormID(), armed->swing, -armed->left);
            return;
        }
        if (armed->used || !Takes(a_target)) return;
        if (a_immune) {
            logger::debug("[Hit] {:08X} -> {:08X}: swing {:03X}, no stagger: inside Blade and Blunt's cooldown", id,
                a_target->GetFormID(), armed->swing);
            return;
        }
        if (Apply(a_attacker, a_target, armed->swing, a_blocked ? "hit, blocked" : "hit", armed->parrySpell)) {
            armed->used = true;
            armed->target = a_target->GetFormID();
        }
    }

    void OnEffectApplied(RE::Actor* a_caster, RE::Actor* a_target, RE::FormID a_effect)
    {
        if (!a_caster || !a_target || a_caster == a_target) return;
        if (a_effect == kEffect_Floored && Forms::IsHumanoid(a_target))
            OpenFollowUp(a_caster, a_target, 0.8F);
        else if (a_effect == kEffect_FootStamp && Forms::IsHumanoid(a_target))
            OpenFollowUp(a_caster, a_target, 1.0F);
    }

    void Update(float a_delta)
    {
        for (auto it = g_armed.begin(); it != g_armed.end();) {
            it->left -= a_delta;
            if (it->left <= 0.0F && !it->used && !std::exchange(it->reported, true))
                logger::debug("[Arm] {:08X} swing {:03X} ran out without a hit", it->id, it->swing);
            it = it->left <= -kRememberedSeconds ? g_armed.erase(it) : it + 1;
        }
        for (auto it = g_followUps.begin(); it != g_followUps.end();) {
            const auto actor = it->handle.get();
            if (!actor || actor->GetFormID() != it->id) {
                it = g_followUps.erase(it);
                continue;
            }
            it->left -= a_delta;
            const bool over = it->left <= 0.0F || actor->IsDead();
            if (!over) {
                // A write the active graph refused (the player in first person) is tried again.
                if (!it->written && actor->Is3DLoaded()) it->written = actor->SetGraphVariableBool(FollowUpVar(), true);
                ++it;
                continue;
            }
            if (it->written && actor->Is3DLoaded()) actor->SetGraphVariableBool(FollowUpVar(), false);
            it = g_followUps.erase(it);
        }
        for (auto it = g_hitCombos.begin(); it != g_hitCombos.end();) {
            const auto actor = it->handle.get();
            if (!actor || actor->GetFormID() != it->id) {
                it = g_hitCombos.erase(it);
                continue;
            }
            if (it->armed > 0.0F) {
                it->armed -= a_delta;
                if (it->armed <= 0.0F && it->open <= 0.0F) logger::debug("[HitCombo] {:08X} ran out without a hit", it->id);
            }
            if (it->open > 0.0F) {
                it->open -= a_delta;
                // A write the active graph refused (the player in first person) is tried again.
                if (it->open > 0.0F && !actor->IsDead()) {
                    if (!it->written && actor->Is3DLoaded()) it->written = actor->SetGraphVariableBool(HitComboVar(), true);
                } else {
                    if (it->written && actor->Is3DLoaded()) actor->SetGraphVariableBool(HitComboVar(), false);
                    it->written = false;
                    it->open = 0.0F;
                }
            }
            it = it->armed <= 0.0F && it->open <= 0.0F ? g_hitCombos.erase(it) : it + 1;
        }
    }

    void Reset()
    {
        g_armed.clear();
        g_followUps.clear();  // the loaded graphs start false
        g_hitCombos.clear();
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !Forms::Available()) return;
        // The timed abilities a save made in the middle of a parry may hold. (The script-era
        // ability and perks are not in the ESP any more: the engine drops them on load.)
        for (const auto id : { Forms::kSpell_DamageImmunity, Forms::kSpell_ParryAttackDamage })
            if (auto* spell = Forms::Get<RE::SpellItem>(id); spell && player->HasSpell(spell)) {
                player->RemoveSpell(spell);
                logger::info("[Legacy] spell {:03X} taken off the player", static_cast<std::uint32_t>(id));
            }
        if (auto* perk = Forms::Get<RE::BGSPerk>(Forms::kPerk_StaggerResistance); perk && player->HasPerk(perk)) {
            player->RemovePerk(perk);
            logger::info("[Legacy] perk 819 taken off the player");
        }
    }
}
