#include "Macros.h"

#include "AddonMacros.h"
#include "Forms.h"
#include "HitResponses.h"
#include "HitStop.h"
#include "Settings.h"

#include <unordered_map>

namespace FHIS::Macros {
    namespace {
        enum class Kind : std::uint8_t {
            kSwing,         // form: the swing's id (HitResponses)
            kLayer,         // seconds
            kCastSelf,      // form: spell
            kCastAimed,     // form: spell
            kTimedAbility,  // form: ability, seconds
            kGhost,         // seconds
            kHitStopOn,
            kHitStopOff,
            kHitCombo,
        };
        // The visuals the INI can turn off ([Effects], Settings).
        enum class Visual : std::uint8_t { kNone, kGlow, kDust };
        struct Macro {
            std::string_view name;  // after "$"
            Kind             kind;
            RE::FormID       form = 0;
            float            seconds = 0.0F;
            Visual           visual = Visual::kNone;
        };
        // The mod's Payload Interpreter config of 1.8, as a table.
        // The "_Trigger" names and $ShieldPush cast their stagger at once in 1.8, without a hit, at whatever
        // stood in touch range. They arm a swing like the others: the stagger needs a hit (user decision
        // 2026-12-15). At point-blank range the hit is registered now (measured: 72 strikes, every one that a
        // target in reach would have taken had its hit), the names stay for the clips that use them.
        constexpr Macro kMacros[] = {
            { "HitDown", Kind::kSwing, 0x836 },      { "HitDown_Trigger", Kind::kSwing, 0x836 },
            { "HitUP", Kind::kSwing, 0x834 },        { "HitUP_Trigger", Kind::kSwing, 0x834 },
            { "HitLeft", Kind::kSwing, 0x838 },      { "HitLeft_Trigger", Kind::kSwing, 0x838 },
            { "HitRight", Kind::kSwing, 0x83A },     { "HitRight_Trigger", Kind::kSwing, 0x83A },
            { "HitStabIn", Kind::kSwing, 0x83C },
            { "HitStabOut", Kind::kSwing, 0x83E },   { "HitStabOut_Trigger", Kind::kSwing, 0x83E },
            { "HitPush", Kind::kSwing, 0x840 },      { "HitPush_Trigger", Kind::kSwing, 0x840 },
            { "HitPushX2", Kind::kSwing, 0x842 },    { "HitPushX2_Trigger", Kind::kSwing, 0x842 },
            { "HitPushX3", Kind::kSwing, 0x84F },    { "HitPushX3_Trigger", Kind::kSwing, 0x84F },
            { "ShieldPush", Kind::kSwing, 0x840 }, { "ShieldPushX2", Kind::kSwing, 0x842 },
            { "KnockDown", Kind::kSwing, 0x81A },    { "KnockDown_Trigger", Kind::kSwing, 0x81A },
            { "FootStamp", Kind::kSwing, 0x850 },    { "FootStamp_Trigger", Kind::kSwing, 0x850 },
            { "BodyStamp", Kind::kSwing, 0x851 },    { "BodyStamp_Trigger", Kind::kSwing, 0x851 },
            { "Shield Flip", Kind::kSwing, 0x830 },  { "Shield Flip_Trigger", Kind::kSwing, 0x830 },
            { "Parry_Stagger", Kind::kSwing, 0x808 }, { "Parry_Stagger_Trigger", Kind::kSwing, 0x808 },
            { "Layer_2", Kind::kLayer, 0, 0.36F },
            { "OnHit_T", Kind::kHitCombo },
            { "FHFX", Kind::kCastSelf, 0x828, 0.0F, Visual::kGlow },
            { "FHFX_Body", Kind::kCastSelf, 0x829, 0.0F, Visual::kGlow },
            { "FHFX_Foot_R", Kind::kCastSelf, 0x829, 0.0F, Visual::kGlow },
            { "FHFX_Foot_L", Kind::kCastSelf, 0x829, 0.0F, Visual::kGlow },
            { "FHFX_LHand", Kind::kCastSelf, 0x829, 0.0F, Visual::kGlow },
            { "FHFX_Shield", Kind::kTimedAbility, 0x82B, 0.8F, Visual::kGlow },
            { "FMelee_Dust", Kind::kCastAimed, 0x825, 0.0F, Visual::kDust },
            { "FMelee_GDust", Kind::kTimedAbility, 0x868, 3.0F, Visual::kDust },
            { "FMelee_GDust2", Kind::kTimedAbility, 0x86A, 3.0F, Visual::kDust },
            { "FH_Dodge", Kind::kGhost, 0, 0.5F },
            { "SlowTimeF_on", Kind::kHitStopOn },
            { "SlowTimeF_off", Kind::kHitStopOff },
        };

        struct Hash {
            std::size_t operator()(const RE::BSFixedString& s) const noexcept { return std::hash<const void*>{}(s.data()); }
        };
        // What a payload names: a built-in macro, an add-on's, or nothing.
        struct Known {
            const Macro*              builtin = nullptr;
            const AddonMacros::Macro* addon = nullptr;
        };
        // payload -> what it names. The key keeps the string alive, so its pointer is not reused while the
        // entry is here.
        std::unordered_map<RE::BSFixedString, Known, Hash> g_known;

        Known Find(const RE::BSFixedString& a_payload)
        {
            if (const auto it = g_known.find(a_payload); it != g_known.end()) return it->second;
            if (g_known.size() > 4096) g_known.clear();
            Known            found;
            std::string_view text(a_payload.data(), a_payload.size());
            if (!text.empty() && text.front() == '$') {
                text.remove_prefix(1);
                while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
                for (const auto& m : kMacros)
                    if (m.name == text) {
                        found.builtin = &m;
                        break;
                    }
                if (!found.builtin) found.addon = AddonMacros::Find(text);
                if (!found.builtin && !found.addon) logger::debug("[Macro] '${}' is not one of the mod's macros", text);
            }
            g_known.emplace(a_payload, found);
            return found;
        }

        // Spends a cost: < 0 is all of it.
        void Spend(RE::Actor* a_actor, RE::ActorValue a_value, float a_amount)
        {
            if (a_amount == 0.0F) return;
            auto*       owner = a_actor->AsActorValueOwner();
            const float now = owner->GetActorValue(a_value);
            const float take = a_amount < 0.0F ? now : (std::min)(a_amount, (std::max)(now, 0.0F));
            if (take > 0.0F) owner->DamageActorValue(a_value, take);
        }

        void RunAddon(RE::Actor* a_actor, const AddonMacros::Macro& a_macro)
        {
            logger::debug("[Macro] {:08X} ${} (add-on, {})", a_actor->GetFormID(), a_macro.name, a_macro.file);
            switch (a_macro.kind) {
            case AddonMacros::Kind::kAimed:
                if (auto* caster = a_actor->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant))
                    for (const auto id : a_macro.spells)
                        if (auto* spell = RE::TESForm::LookupByID<RE::SpellItem>(id))
                            caster->CastSpellImmediate(spell, false, nullptr, 1.0F, false, 0.0F, a_actor);
                Spend(a_actor, RE::ActorValue::kStamina, a_macro.stamina);
                Spend(a_actor, RE::ActorValue::kMagicka, a_macro.magicka);
                break;
            case AddonMacros::Kind::kParry:
                HitResponses::ArmSwing(a_actor, HitResponses::kSwingParry, a_macro.spells.front());
                break;
            }
        }

        // The engine's per-actor ghost setter (what Papyrus Actor.SetGhost and Payload
        // Interpreter's @SETGHOST call); its ids follow Actor::IsGhost in the Address Library.
        void SetGhost(RE::Actor* a_actor, bool a_ghost)
        {
            using func_t = void(RE::Actor*, bool);
            static REL::Relocation<func_t> func{ RELOCATION_ID(36287, 37276) };
            func(a_actor, a_ghost);
        }

        enum class Timed : std::uint8_t { kAbility, kGhost, kLayer };
        struct Running {
            RE::ActorHandle handle;
            RE::FormID      id = 0;
            Timed           what = Timed::kAbility;
            RE::FormID      form = 0;  // kAbility
            float           left = 0.0F;
        };
        std::vector<Running> g_running;  // main thread

        const RE::BSFixedString& LayerVar()
        {
            static const RE::BSFixedString name("bFH_Layer2");
            return name;
        }
        void End(RE::Actor* a_actor, const Running& a_running)
        {
            switch (a_running.what) {
            case Timed::kAbility:
                if (auto* spell = Forms::Get<RE::SpellItem>(a_running.form)) a_actor->RemoveSpell(spell);
                break;
            case Timed::kGhost:
                SetGhost(a_actor, false);
                break;
            case Timed::kLayer:
                a_actor->SetGraphVariableBool(LayerVar(), false);
                break;
            }
        }

        // Starts or extends a timed state; `begin` runs only when it was not running.
        template <class Begin>
        void Start(RE::Actor* a_actor, Timed a_what, RE::FormID a_form, float a_seconds, Begin a_begin)
        {
            const auto id = a_actor->GetFormID();
            for (auto& r : g_running)
                if (r.id == id && r.what == a_what && r.form == a_form) {
                    r.left = (std::max)(r.left, a_seconds);
                    return;
                }
            if (!a_begin()) return;
            g_running.push_back({ a_actor->GetHandle(), id, a_what, a_form, a_seconds });
        }

        void Cast(RE::Actor* a_actor, RE::FormID a_spell, RE::Actor* a_target)
        {
            auto* spell = Forms::Get<RE::SpellItem>(a_spell);
            auto* caster = a_actor->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
            if (spell && caster) caster->CastSpellImmediate(spell, false, a_target, 1.0F, false, 0.0F, a_actor);
        }
    }

    void Run(RE::Actor* a_actor, const RE::BSFixedString& a_payload)
    {
        if (!a_actor || a_payload.empty() || !Forms::Available()) return;
        const auto known = Find(a_payload);
        if (a_actor->IsDead()) return;
        if (known.addon) return RunAddon(a_actor, *known.addon);
        const auto* m = known.builtin;
        if (!m) return;
        if ((m->visual == Visual::kGlow && !Settings::Get().powerAttackGlow) ||
            (m->visual == Visual::kDust && !Settings::Get().dust)) {
            logger::debug("[Macro] {:08X} ${} off in the INI", a_actor->GetFormID(), m->name);
            return;
        }
        logger::debug("[Macro] {:08X} ${}", a_actor->GetFormID(), m->name);
        switch (m->kind) {
        case Kind::kSwing:
            HitResponses::ArmSwing(a_actor, m->form);
            break;
        case Kind::kLayer:
            Start(a_actor, Timed::kLayer, 0, m->seconds, [&] { return a_actor->SetGraphVariableBool(LayerVar(), true); });
            break;
        case Kind::kCastSelf:
        case Kind::kCastAimed:
            Cast(a_actor, m->form, nullptr);
            break;
        case Kind::kTimedAbility:
            Start(a_actor, Timed::kAbility, m->form, m->seconds, [&] {
                auto* spell = Forms::Get<RE::SpellItem>(m->form);
                return spell && a_actor->AddSpell(spell);
            });
            break;
        case Kind::kGhost:
            Start(a_actor, Timed::kGhost, 0, m->seconds, [&] {
                if (a_actor->IsGhost()) return false;  // someone else's: not ours to end
                SetGhost(a_actor, true);
                return true;
            });
            break;
        case Kind::kHitStopOn:
            if (a_actor->IsPlayerRef()) HitStop::Start();
            break;
        case Kind::kHitStopOff:
            if (a_actor->IsPlayerRef()) HitStop::Stop();
            break;
        case Kind::kHitCombo:
            HitResponses::ArmHitCombo(a_actor);
            break;
        }
    }

    void Update(float a_delta)
    {
        for (auto it = g_running.begin(); it != g_running.end();) {
            const auto actor = it->handle.get();
            if (!actor || actor->GetFormID() != it->id) {
                it = g_running.erase(it);
                continue;
            }
            it->left -= a_delta;
            if (it->left > 0.0F && !actor->IsDead()) {
                ++it;
                continue;
            }
            End(actor.get(), *it);
            it = g_running.erase(it);
        }
    }

    void Reset()
    {
        for (const auto& r : g_running)
            if (const auto actor = r.handle.get(); actor && actor->GetFormID() == r.id) End(actor.get(), r);
        g_running.clear();
    }
}
