#pragma once

// What happens when a melee hit lands (docs/기능지도.md sections 1-3). It replaces the hidden perk
// StaggerHit (0x84A, "apply combat hit spell"), which only the player could hold, the fourteen
// Swing spells and effects that marked the attacker for 0.2 s, the script FH_Ragdoll with its
// global, and the invisible explosion the victim's stagger clip cast to mark its attacker.
//
// 1. A swing is armed. The clip's annotation ($HitLeft and the like, Macros) arms the actor with
//    a swing kind for 0.5 s: the annotations sit about 0.1 s before the hit frame, and the hit
//    itself lands when the weapon's collision meets the target, a little later still. Swings are
//    named by the FormID their effect had in 1.8.
//
// 2. A melee weapon hit (no projectile) lands on a living target that is not bleeding out and is
//    not guarded by a parry, while the attacker is armed: the matching Stagger spell is cast on
//    the target. With Blade and Blunt loaded, not within five seconds of its last stagger (BladeAndBlunt.h).
//       0x84F HitPushX3 -> 0x877     0x850 FootStamp -> 0x878     0x83E HitStabOut -> 0x874
//       0x830 ShieldFlip -> 0x86E    0x81A KnockDown -> 0x827     0x836 HitDown -> 0x870
//       0x83C HitStabIn -> 0x873 (only when the target is not blocking)
//       0x838 HitLeft -> 0x871       0x851 BodyStamp -> 0x879     0x840 HitPush -> 0x875
//       0x842 HitPushX2 -> 0x876     0x834 HitUp -> 0x86F         0x83A HitRight -> 0x872
//       0x808 Parry -> 0x82F when the attacker's iFH_ParryHit is not 0 (the riposte), else 0x875
//    No clip arms two different swings within 0.8 s (checked over all 1,869 HKX).
//
// 3. Follow-up. The flooring stagger spells (HitPushX2, HitPushX3, FootStamp, the riposte's)
//    carry effect 0x806, which only takes on a humanoid. When it lands, its caster's
//    bFH_FollowUp is true for 0.8 s (1.0 s when the FootStamp mark 0x862 lands): OAR's FollowUp
//    folders swap the caster's power attack for the finisher. This holds however the spell was
//    cast - on a hit, or at once by a $..._Trigger macro. A parry of a humanoid's hit opens the
//    same window on the parrier (ParrySystem).
//    Only the caster is marked: not everyone within an explosion's radius, and not the player
//    for a stagger an NPC dealt.
namespace FHIS::HitResponses {
    // A swing macro ran on a_actor (Macros). a_swing: the swing's id (the 1.8 effect's FormID).
    // a_positional (the "_Trigger" macros and $ShieldPush): the game often registers no hit at point-blank
    // range, where these strikes are made (measured 2026-11-27: 5 of 7 counters without a hit event, at
    // 34-44 units with the bodies overlapping). So the stagger also lands at once, without a hit event, on
    // the one the strike is for - the actor just parried, else the combat target - when it stands in reach
    // (reach + its radius), within Settings' trigger angle of straight ahead (any direction when the bodies
    // overlap), alive, not a ghost, not guarded by a parry and not inside Blade and Blunt's cooldown. Failing that the swing waits for a hit.
    // a_parrySpell (an add-on's parry macro, AddonMacros): the full FormID of the spell the parry swing casts
    // right after a parry instead of the main mod's 0x82F.
    void ArmSwing(RE::Actor* a_actor, RE::FormID a_swing, bool a_positional = false, RE::FormID a_parrySpell = 0);

    // The parry swing's id ($Parry_Stagger).
    inline constexpr RE::FormID kSwingParry = 0x808;

    // $OnHit_T ran on a_actor (Macros): the hit-confirm combo of 1.8 (82E on the attacker, then 884 on a landed
    // hit). If a_actor's weapon hit lands unblocked within 0.5 s, its bFH_HitCombo is true for 0.3 s: OAR's Chain
    // folders swap its next attack (Lawbringer). A hit a parry cancels does not count.
    void ArmHitCombo(RE::Actor* a_actor);

    // A weapon hit landed. a_blocked: the target blocked it. a_immune: BladeAndBlunt::IsImmune as it landed.
    void OnHit(RE::Actor* a_attacker, RE::Actor* a_target, bool a_blocked, bool a_projectile, bool a_immune);

    // Asked as the engine applies a melee hit, a frame before OnHit: whether a stagger of ours is the one this hit
    // gives a_target (or the armed swing already gave it). The hit then keeps the weapon's own stagger out of it:
    // that one came about 5 ms earlier, and the target played the vanilla stagger instead of ours (measured
    // 2026-12-13: bandits on the player, 0 of 30 staggers of ours showed).
    [[nodiscard]] bool ReplacesWeaponStagger(const RE::Actor* a_attacker, RE::Actor* a_target);

    // A magic effect of the mod landed. a_effect: its local FormID.
    void OnEffectApplied(RE::Actor* a_caster, RE::Actor* a_target, RE::FormID a_effect);

    // Opens (or extends) the follow-up window on a_actor, for a_target (the one floored or parried). Also used by
    // ParrySystem. On the player the follow-up then turns to a_target until its hit (FollowUpLock).
    void OpenFollowUp(RE::Actor* a_actor, RE::Actor* a_target, float a_seconds);

    // Once a frame, from the player's update: armed swings, hit-combo and follow-up windows running out.
    void Update(float a_delta);

    // kPostLoadGame / kNewGame: everything forgotten (new graphs start false). The script-era
    // ability and perks are taken off the player where the save still holds them.
    void Reset();
}
