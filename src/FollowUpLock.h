#pragma once

// Follow-up lock (user request 2026-12-09): the follow-up's dash goes at the one it is for.
// While the player's follow-up window is open (HitResponses::OpenFollowUp) and a power attack begins, the body
// turns toward the actor that opened the window - the one floored, or the one parried - every frame, eased at
// 12 per second, until the attack's first HitFrame. The camera keeps looking where it did. Ends early on
// attackStop, after 2 s, or when the target is gone, dead or unloaded. The player only, third person only.
// The clip's AMR dash follows the body: the Animation Injector runtime steers the player's root motion onto
// the heading (as it does under TDM's lock-on).
//
// A power attack begins: the player's preHitFrame (the attack clips carry it, 0.02-0.16 s in) while it is power
// attacking. Neither the attack state nor IsPowerAttacking tells a new action: NBTP links a riposte straight into
// the follow-up with both unchanged and no attackStop between (12-09 in game: the state stayed 1, power stayed on).
// The attack that opened the window is past its preHitFrame, so it does not count.
namespace FHIS::FollowUpLock {
    // HitResponses::OpenFollowUp on the player: whom the window is for, and for how long it is open.
    void NoteTarget(RE::Actor* a_target, float a_seconds);
    // The player's preHitFrame, HitFrame or attackStop (Events).
    void OnPreHitFrame();
    void OnHitFrame();
    void OnAttackStop();
    // Once a frame (Events, player update): the window runs out, the body turns while locked.
    void Update(float a_delta);
    // kPostLoadGame / kNewGame.
    void Reset();
}
