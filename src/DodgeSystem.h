#pragma once

// The FH_Dodge half of ParryAttack.psc (docs/기능지도.md section 6).
//
// The dodge's invulnerability (0.5 s) is data now and applies to every actor: ForHonor.xml
// registers FH_Dodge with iframeOn duration="0.5" (Animation Injector). A registered function
// cannot carry the stamina cost for a clip that is not an Animation Injector action, so the
// plugin takes the stamina itself ([Dodge] fStaminaCost, 10 by default), from any actor that sends FH_Dodge.
// The player's reward stays the player's: while the player's dodge is active (0.5 s), the
// HitFrame of the player's combat target stops the game for a moment (HitStop).
//
// The watched actor is kept as an ActorHandle and re-resolved on use (safety rule 2).
namespace FHIS::DodgeSystem {
    void OnDodge(RE::Actor* a_actor);

    // From the Character animation hook; ignored unless a_source is the watched actor
    // and the dodge is still active.
    void OnHitFrame(RE::Actor* a_source);

    void Update(float a_delta);
    void Reset();
}
