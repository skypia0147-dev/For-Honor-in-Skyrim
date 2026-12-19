#include "Forms.h"

#include "Settings.h"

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
        need(Get<RE::BGSSoundDescriptorForm>(kSound_PowerAttack) != nullptr, "0x80C FHPSound (SNDR)");
        need(Get<RE::TESGlobal>(kGlobal_LeftRight) != nullptr, "0x890 FH_LeftRightAttacks (GLOB)");
        need(Get<RE::TESGlobal>(kGlobal_DodgeStamina) != nullptr, "0x891 FH_DodgeStaminaCost (GLOB)");
        need(Get<RE::TESGlobal>(kGlobal_NpcMovesets) != nullptr, "0x892 FH_NPCMovesets (GLOB)");
        logger::info("{} found", kPlugin);
    }

    int ApplySettings()
    {
        if (!g_available) return 0;
        const auto& s = Settings::Get();
        int         written = 0;
        if (auto* global = Get<RE::TESGlobal>(kGlobal_LeftRight)) {
            global->value = s.leftRight ? 1.0F : 0.0F;
            ++written;
        }
        if (auto* global = Get<RE::TESGlobal>(kGlobal_DodgeStamina)) {
            global->value = s.dodgeStaminaCost;
            ++written;
        }
        if (auto* global = Get<RE::TESGlobal>(kGlobal_NpcMovesets)) {
            global->value = s.npcMovesets ? 1.0F : 0.0F;
            ++written;
        }
        // The sound is muted, not unplayed: the clips' SoundPlay.FHPSound is the engine's.
        if (auto* form = Get<RE::BGSSoundDescriptorForm>(kSound_PowerAttack)) {
            if (auto* def = skyrim_cast<RE::BGSStandardSoundDef*>(form->soundDescriptor)) {
                static const auto original = def->soundCharacteristics.staticAttenuation;
                // 100 dB, the Creation Kit's most
                def->soundCharacteristics.staticAttenuation = s.powerAttackSound ? original : std::uint16_t{ 10000 };
                ++written;
            }
        }
        return written;
    }

    bool IsHumanoid(RE::Actor* a_actor) { return a_actor && a_actor->HasKeywordString("ActorTypeNPC"sv); }
}
