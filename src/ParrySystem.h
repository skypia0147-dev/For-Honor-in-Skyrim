#pragma once

// The parry of ParryAttack.psc (docs/기능지도.md section 2), for every actor that plays a clip
// with the parry annotations - the player and NPCs alike (user decision 2026-11-27: an NPC that
// parries gets the same riposte, damage and stamina).
//
//   ParryStart    a parry stance (7 light attacks). A blocked hit is answered with a riposte.
//   ParryStart2   a block window inside an attack (39 clips). The attack itself is the counter.
//   ParryStop / attackStop   the window closes.
//
//   While the window is open: graph bool isBlocking = true (the engine treats hits as blocked),
//   the actor is guarded (IsGuarded: no damage, no stagger from physical hits), and the ability
//   0x802 is on it for its spell part (incoming spell magnitude x0).
//
//   A blocked hit in the window (the actor is the hit's target):
//     t+0.0  stamina +20 three times, 0.5 s apart (first at t+0.5)
//            iFH_ParryHit = 1 (ParryStart) or 2 (ParryStart2)
//            the attacker is a humanoid: the follow-up window opens too (HitResponses)
//            the parry sound 0x880 at the actor (not explosion 0x881: its collision sphere
//            refused a pair placed then), recoilStart to the attacker
//            metal sparks at the middle of the parrier's shield, or of its weapon without one
//            hit stop if the actor is the player (HitStop), attack damage ability 0x805
//     t+0.1  ParryStart only: attackPowerStartInPlace to the actor - the riposte, which OAR's
//            Parry folders swap for the riposte clip while iFH_ParryHit is 1
//     t+1.4  attack damage ability removed, the guard and 0x802 end (t+1.5 for ParryStart2)
//     t+1.5  iFH_ParryHit = 0 (t+1.6 for ParryStart2)
//   Times are game seconds from the frame delta.
//
// State is kept per actor, keyed by FormID with an ActorHandle re-resolved on every use (safety
// rule 2). Everything the system changed on an actor is put back on every way out: the timeline
// ending, load, new game, death, unload (checklist 6-2).
namespace FHIS::ParrySystem {
    enum class Window : std::uint8_t {
        kClosed,
        kParry,    // ParryStart
        kCounter,  // ParryStart2
    };

    void OnWindowOpen(RE::Actor* a_actor, Window a_kind);
    void OnWindowClose(RE::Actor* a_actor);

    // a_aggressor may be null (a hit without an actor behind it): the hit still counts,
    // nothing is sent to an attacker. Ignored unless a_actor's window is open.
    void OnBlockedHit(RE::Actor* a_actor, RE::Actor* a_aggressor);

    // Once a frame, from the player's update: every tracked actor's timers.
    void Update(float a_delta);

    // kPostLoadGame / kNewGame: every tracked actor restored and forgotten.
    void Reset();

    [[nodiscard]] Window Current(const RE::Actor* a_actor);

    // True from the window opening until it closes, or until the timeline's protection ends
    // (t+1.4) when a hit was parried. While true the hit hook (Events) cancels the damage and the
    // stagger of every physical hit the actor takes, for the player and NPCs alike: this is what
    // the damage immunity perk and the stagger resistance perk did for the player.
    [[nodiscard]] bool IsGuarded(const RE::Actor* a_actor);

    // The actor whose hit a_actor parried, while that parry's timeline runs; an empty handle otherwise.
    [[nodiscard]] RE::ActorHandle Parried(const RE::Actor* a_actor);
}
