#pragma once

// "Blade and Blunt - A Combat Overhaul" (Nexus 34549): after a stagger an actor, the player or an NPC, takes
// no other for five seconds. Its own stagger effects start that time and ask for it themselves, so a stagger
// another mod casts did neither: an FHIS stagger landed in the middle of it, and one after another.
// With that mod loaded our staggers keep the same rule. Without it nothing here does anything.
//
// The time is its spell MAG_StaggerCooldownSpell (BladeAndBlunt.esp 0x819), known by the keyword
// MAG_StaggerCooldownKeyword (0xADA123, which its ESP injects into Update.esm) on the active effect.
// Read from its 4.0.6 ESP and scripts. Its perk that would stop every stagger never holds on a PC.
namespace FHIS::BladeAndBlunt {
    // kDataLoaded: whether the mod is there.
    void Resolve();

    // Whether a_target is inside the five seconds. For a hit this is asked when the hit lands (Events), not when
    // it is handled a frame later: by then the mod's own stagger for the same hit may have started the time.
    [[nodiscard]] bool IsImmune(RE::Actor* a_target);

    // A stagger of ours was cast on a_target: its five seconds begin.
    void StartImmunity(RE::Actor* a_target);
}
