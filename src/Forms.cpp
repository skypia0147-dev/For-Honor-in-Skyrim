#include "Forms.h"

namespace FHIS::Forms {
    namespace {
        bool g_available = false;
    }

    bool Available() { return g_available; }

    void Resolve()
    {
        auto* data = RE::TESDataHandler::GetSingleton();
        g_available = data && data->LookupModByName(kPlugin) != nullptr;
        if (!g_available) {
            logger::warn("{} is not loaded: the plugin stays off", kPlugin);
            return;
        }
        // Each record the plugin needs, named once in the log when it is missing.
        const auto need = [](bool found, const char* what) {
            if (!found) logger::warn("record missing in {}: {}", kPlugin, what);
        };
        need(Get<RE::SpellItem>(kSpell_DamageImmunity) != nullptr, "0x802 SP_DamageImmunity");
        need(Get<RE::SpellItem>(kSpell_ParryAttackDamage) != nullptr, "0x805 SP_ParryAttackDamage");
        need(Get<RE::SpellItem>(kSpell_StaggerParry) != nullptr, "0x82F SP_Stagger_Parry");
        need(Get<RE::SpellItem>(kSpell_StaggerHitPush) != nullptr, "0x875 SP_Stagger_HitPush");
        need(Get<RE::BGSSoundDescriptorForm>(kSound_ParryBlock) != nullptr, "0x880 the parry sound (SNDR)");
        logger::info("{} found", kPlugin);
    }

    bool IsHumanoid(RE::Actor* a_actor) { return a_actor && a_actor->HasKeywordString("ActorTypeNPC"sv); }
}
