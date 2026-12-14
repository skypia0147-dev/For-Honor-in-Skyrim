#pragma once

// The mod's Payload Interpreter macros, run by the plugin (docs/계획서.md 5-1, 5-2).
//
// The clips carry annotations such as "PIE.$HitLeft". The engine sends them as the event "PIE"
// with the payload "$HitLeft", whether Payload Interpreter is installed or not; the plugin reads
// the payload itself, so the clips are unchanged and Payload Interpreter is not needed. The mod
// ships no Payload Interpreter config any more, so an installed Payload Interpreter finds these
// names undefined and does nothing: each macro runs once.
//
//   swing     $HitLeft $HitRight $HitDown $HitUP $HitPush $HitPushX2 $HitPushX3 $HitStabIn
//             $HitStabOut $KnockDown $FootStamp $BodyStamp $Shield Flip $Parry_Stagger
//                 the actor's next hit within 0.5 s staggers its target that way (HitResponses).
//                 This was a spell cast on oneself and a 0.2 s effect; now it is remembered.
//             $<swing>_Trigger, $ShieldPush, $ShieldPushX2: the same, and at once on the one the strike is
//                 for when it stands in reach (HitResponses::ArmSwing: no hit is registered at point-blank
//                 range). In 1.8 these cast their stagger at whatever stood near.
//   layer     $Layer_2      bFH_Layer2 = true for 0.36 s: the next attack branches (OAR Layer folders)
//   hit combo $OnHit_T      the actor's next unblocked hit within 0.5 s sets bFH_HitCombo for 0.3 s
//                           (HitResponses; Lawbringer's Chain folder)
//   effects   $FHFX $FHFX_Body $FHFX_Foot_R $FHFX_Foot_L $FHFX_LHand   a spell cast on oneself
//             $FMelee_Dust                                              an aimed spell (dust)
//             $FHFX_Shield (0.8 s) $FMelee_GDust $FMelee_GDust2 (3 s)   an ability for that long
//   dodge     $FH_Dodge     0.5 s as a ghost
//   "PIE.Shield_Hit" and "PIE.Fist_Hit", without the $, are not macros: they mark whose strike it is (StrikeSound).
//   hit stop  $SlowTimeF_on / $SlowTimeF_off   the player's hit stop (HitStop, Settings)
//
// An add-on's own macros come from its INI (AddonMacros); a built-in one of the same name wins.
//
// A payload is read once: its BSFixedString is the key of a table, so no text is compared or
// built per event (safety rule 3). An unknown name is remembered as nothing.
namespace FHIS::Macros {
    // Main thread. a_payload: the "PIE" event's payload as the engine sent it.
    void Run(RE::Actor* a_actor, const RE::BSFixedString& a_payload);

    // Once a frame, from the player's update: timed abilities, ghosts and layer flags running out.
    void Update(float a_delta);

    // kPostLoadGame / kNewGame: everything timed is put back on the actors still there.
    void Reset();
}
