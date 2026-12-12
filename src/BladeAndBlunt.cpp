#include "BladeAndBlunt.h"

namespace FHIS::BladeAndBlunt {
    namespace {
        // Full FormIDs, 0 without the mod (safety rule 2: the forms are looked up at each use).
        RE::FormID g_cooldownSpell = 0, g_cooldownKeyword = 0;
    }

    void Resolve()
    {
        g_cooldownSpell = g_cooldownKeyword = 0;
        constexpr auto kPlugin = "BladeAndBlunt.esp"sv;
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data || !data->LookupModByName(kPlugin)) return;
        const auto* spell = data->LookupForm<RE::SpellItem>(0x819, kPlugin);
        const auto* keyword = data->LookupForm<RE::BGSKeyword>(0xADA123, "Update.esm"sv);
        if (!spell || !keyword) {
            logger::warn("{} found, but not its stagger cooldown (spell {}, keyword {}): staggers ignore it", kPlugin,
                spell != nullptr, keyword != nullptr);
            return;
        }
        g_cooldownSpell = spell->GetFormID();
        g_cooldownKeyword = keyword->GetFormID();
        logger::info("{} found: staggers keep its stagger cooldown", kPlugin);
    }

    bool IsImmune(RE::Actor* a_target)
    {
        if (!a_target || !g_cooldownKeyword) return false;
        auto* keyword = RE::TESForm::LookupByID<RE::BGSKeyword>(g_cooldownKeyword);
        auto* magicTarget = a_target->AsMagicTarget();
        return keyword && magicTarget && magicTarget->HasMagicEffectWithKeyword(keyword, nullptr);
    }

    void StartImmunity(RE::Actor* a_target)
    {
        if (!a_target || !g_cooldownSpell) return;
        // The spell's delivery is Self: the target casts it on itself.
        auto* spell = RE::TESForm::LookupByID<RE::SpellItem>(g_cooldownSpell);
        auto* caster = a_target->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
        if (spell && caster) caster->CastSpellImmediate(spell, false, a_target, 1.0F, false, 0.0F, nullptr);
    }
}
