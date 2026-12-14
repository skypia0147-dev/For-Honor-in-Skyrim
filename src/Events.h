#pragma once

// Where the plugin listens. Everything here runs on the main thread and only forwards.
namespace FHIS::Events {
    // Animation events every actor's graph sends: vtable hooks on
    // BSTEventSink<BSAnimationGraphEvent>::ProcessEvent (slot 1) of VTABLE_PlayerCharacter[2]
    // and VTABLE_Character[2]. Names are compared against BSFixedStrings built once (safety rule 3).
    //   ParryStart, ParryStart2, ParryStop, attackStop -> ParrySystem (any actor)
    //   preHitFrame, HitFrame, attackStop              -> FollowUpLock (the player)
    //   FH_Dodge                                       -> DodgeSystem (any actor)
    //   HitFrame                                       -> DodgeSystem (the one actor it watches)
    //   PIE (with its payload)                         -> Macros (any actor)
    //   PIE.Shield_Hit, PIE.Fist_Hit, preHitFrame, HitFrame, attackStop -> StrikeSound (any actor, at once, not queued)
    void InstallAnimationHooks();

    // PlayerCharacter::Update (VTABLE_PlayerCharacter[0], slot 0xAD): drives every timer of every
    // tracked actor with the frame delta (rule 4-4). No threads.
    void InstallUpdateHook();

    // The physical hit, before its damage is applied: the call inside the engine's hit handler
    // (Address Library 37673 / 38627) to the function that applies a HitData to its target
    // (37633 / 38586) - the site Valhalla Combat and others hook. For a guarded target
    // (ParrySystem::IsGuarded) the hit's damage, stagger and push are set to 0, for the player and
    // NPCs alike.
    // The call is found by searching the handler for it, so no offset is assumed and every
    // runtime the Address Library covers is served (the offset differs: 0x3C0 on 1.5.97, 0x4A8 on
    // 1.6.3xx). Not found, or found more than once: nothing is installed, the player falls back
    // to the old perks (ParrySystem) and an NPC's parry does not cancel damage.
    void InstallHitHook();
    [[nodiscard]] bool HitHookInstalled();

    // Script event sinks (ScriptEventSourceHolder), registered at kDataLoaded:
    //   TESHitEvent                a melee hit landed          -> HitResponses::OnHit
    //                              the target blocked          -> ParrySystem::OnBlockedHit
    //   TESMagicEffectApplyEvent   effect 0x806 or 0x862 landed -> HitResponses::OnEffectApplied
    void RegisterSinks();

    // Nothing is acted on where it is heard: animation events, hits and effects are queued (the
    // sinks may run on any thread) and run from the player's update, in the order they came.
    // kPostLoadGame / kNewGame: what is still queued is dropped.
    void Reset();
}
