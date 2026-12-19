#pragma once

// Records of "For Honor in Skyrim.esp" the plugin touches, and the graph variables it writes
// (docs/기능지도.md). Only FormIDs are kept (safety rule 2): every use looks the form up again
// and gives up quietly when the plugin or the record is missing.
namespace FHIS::Forms {
    inline constexpr std::string_view kPlugin = "For Honor in Skyrim.esp"sv;

    // Local FormIDs (the ESP is ESL-flagged; TESDataHandler::LookupForm resolves them).
    enum : RE::FormID {
        kSpell_DamageImmunity    = 0x802,  // ability: incoming spell magnitude x0 while the parry window is open
        kSpell_ParryAttackDamage = 0x805,  // ability: attack damage x2.5 after a parry
        kSpell_StaggerParry      = 0x82F,  // the riposte's stagger; cast only by a parrier (HitResponses)
        kSpell_StaggerHitPush    = 0x875,  // the plain stagger
        kSound_ParryBlock        = 0x880,  // the parry's sound (SNDR; ParryBlockExplosion 0x881 used to carry it)
        kPerk_StaggerResistance  = 0x819,  // the parrying player's, where the hit hook is not installed (ParrySystem)
        kSound_PowerAttack       = 0x80C,  // FHPSound, played by the clips' SoundPlay.FHPSound (engine)
        kGlobal_LeftRight        = 0x890,  // FH_LeftRightAttacks (short): the OAR Left/Right submods need 1
        kGlobal_DodgeStamina     = 0x891,  // FH_DodgeStaminaCost (float): those submods need this much stamina
        kGlobal_NpcMovesets      = 0x892,  // FH_NPCMovesets (short): every OAR submod needs the player or 1
    };

    // Per-actor graph variables, registered by ForHonor.xml (Animation Injector <VariableRegistry>)
    // and read by the OAR conditions. They replace the globals ParryHit (0x87E) and Parrying
    // (0x869), which were one value for the whole game and so could only ever serve the player.
    //   iFH_ParryHit   1: this actor parried a hit (ParryStart) - its power attack is the riposte
    //                  2: this actor countered a hit (ParryStart2)
    //                  0: neither. The old 1/5 split (humanoid/creature attacker) is gone: what it
    //                  gated - a follow-up only against humanoids - is bFH_FollowUp now.
    //   bFH_FollowUp   this actor just floored a humanoid: its power attack is the follow-up
    inline constexpr const char* kVar_ParryHit = "iFH_ParryHit";
    inline constexpr const char* kVar_FollowUp = "bFH_FollowUp";
    inline constexpr const char* kVar_HitCombo = "bFH_HitCombo";

    // nullptr when the ESP is not loaded or the record is not of type T.
    template <class T>
    [[nodiscard]] T* Get(RE::FormID a_localID)
    {
        auto* data = RE::TESDataHandler::GetSingleton();
        return data ? data->LookupForm<T>(a_localID, kPlugin) : nullptr;
    }

    // True once the ESP is found (checked at kDataLoaded). Every system stays off without it.
    [[nodiscard]] bool Available();
    void               Resolve();

    // The INI's choices the records carry (Settings): the globals the OAR conditions read, and the
    // power attack sound. kDataLoaded, at a change on the settings page, and again at every load and new
    // game: a save holds the globals' values of the session that wrote it. Main thread.
    // Returns how many records were written.
    int ApplySettings();

    // A humanoid: the stagger clips the follow-ups are made for exist only for these.
    [[nodiscard]] bool IsHumanoid(RE::Actor* a_actor);
}
