#pragma once

// The block hit stop: the game all but freezes for a moment when the player parries a hit or
// dodges one. The old spell (0x86D, SlowTime archetype at 0.00001 with a vanilla Papyrus script
// for the screen effect) is not used; the plugin sets the game's time multiplier itself and
// there is no screen effect (user decision 2026-11-27).
//
// Only the player's parries and dodges stop the game: an NPC's never do.
//
// One holder at a time. Start() remembers the multiplier it found and sets Settings' factor;
// when the real-time duration runs out, or on Stop(), that multiplier is put back - unless
// something else changed it meanwhile, in which case it is left alone. The duration is wall-clock
// time (a steady clock, not the frame delta): the delta is game time, which the stop slows.
namespace FHIS::HitStop {
    // Uses Settings' factor and duration. A second Start while one runs restarts the duration.
    // Does nothing when Settings turns it off.
    void Start();
    void Stop();

    void Update(float a_delta);  // from the player's update

    // kPostLoadGame / kNewGame, and the player's death: the multiplier is given back at once.
    void Reset();

    [[nodiscard]] bool Active();
}
