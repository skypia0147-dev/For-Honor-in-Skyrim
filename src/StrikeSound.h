#pragma once

// The sound of a strike made with the shield or the body (kick, shoulder, elbow, head). The engine picks a hit's
// impact sound from the weapon in the hit, so these sounded like the sword or mace in the hand. Up to 1.8 the
// clips cast an invisible explosion at the hit frame for the right sound: it was heard on a miss too, and on top
// of the weapon's sound on a hit.
//
// The clip now says whose strike it is, with an annotation a little before the strike (0.03-0.17 s):
//   Shield_Hit  the shield the actor holds (ARMO BIDS, the set a vanilla shield bash uses)
//   Fist_Hit    the attacker's bare hands (RACE NAM5, the set an unarmed attack uses)
// Plain events, registered in ForHonor.xml (Animation Injector).
// When the strike lands, the engine's own impact sound is that one. A miss has no impact sound. Damage, stagger,
// block and the hit's target are not touched.
//
// The mark holds from the annotation on: where Precision makes the hit, it can come before the clip's HitFrame,
// more than 0.2 s after it when several stand side by side (the Warlord's backward power attack, measured
// 2026-12-15), or without any HitFrame nearby (59 of the body strikes). It waits for the HitFrame (shield 0.6 s,
// body 0.45 s at most) and lasts 0.4 s from there. The next strike's preHitFrame or HitFrame and attackStop end
// it, so it does not reach a following weapon strike.
namespace FHIS::StrikeSound {
    enum class Striker : std::uint8_t {
        kShield,
        kBody
    };

    // Heard in the animation event hook, before the engine acts on the same event (any thread).
    void Arm(RE::Actor* a_actor, Striker a_striker);  // Shield_Hit, Fist_Hit
    void OnPreHitFrame(RE::Actor* a_actor);
    void OnHitFrame(RE::Actor* a_actor);
    void OnAttackStop(RE::Actor* a_actor);

    // BGSImpactManager's BGSCombatImpactEvent sink (vtable hook, slot 1 of VTABLE_BGSImpactManager[1]): for a
    // marked strike the hit looks like one without a weapon (a bash for the shield) while the engine picks the
    // sound, and is put back right after. A shield strike of an actor without a shield, or with one that has no
    // impact set, keeps the weapon's sound.
    void InstallHook();

    // Once a frame, from the player's update: marks running out.
    void Update(float a_delta);

    // kPostLoadGame / kNewGame: everything forgotten.
    void Reset();
}
