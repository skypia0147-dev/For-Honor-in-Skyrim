#pragma once

// SKSE\Plugins\ForHonorInSkyrim.ini. The file is optional: defaults apply without it.
// Replaces the MCM page (FHIS_MCM) and the SlowTime global.
namespace FHIS::Settings {
    struct Values {
        // [HitStop] the freeze when the player parries or dodges a hit (HitStop.h).
        // The defaults are a first guess to be tuned in game until the stop is felt.
        bool  hitStop         = true;    // bEnabled
        float hitStopFactor   = 0.05F;   // fFactor: the time multiplier during the stop (0.01-1)
        float hitStopSeconds  = 0.12F;   // fSeconds: its length in real seconds (0-1)

        // [Stagger] how far to either side of straight ahead the target of a "_Trigger" macro may stand
        // for its stagger to land without a hit event, in degrees (HitResponses).
        // (Whether a hit is parried is the game's own block check: within fCombatHitConeAngle, 35.)
        float triggerAngle    = 90.0F;   // fTriggerAngle (0-180)

        bool  debugLog        = false;   // [Debug] bDebugLog
    };

    [[nodiscard]] const Values& Get();
    void                        Load();  // kDataLoaded
}
