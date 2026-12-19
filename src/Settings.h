#pragma once

#include <span>
#include <variant>

// SKSE\Plugins\ForHonorInSkyrim.ini. The file is optional: defaults apply without it.
// Replaces the MCM page (FHIS_MCM) and the SlowTime global.
namespace FHIS::Settings {
    struct Values {
        // [HitStop] the freeze when the player parries or dodges a hit (HitStop.h).
        // The defaults are a first guess to be tuned in game until the stop is felt.
        bool  hitStop         = true;    // bEnabled
        float hitStopFactor   = 0.05F;   // fFactor: the time multiplier during the stop (0.01-1)
        float hitStopSeconds  = 0.12F;   // fSeconds: its length in real seconds (0-1)

        // [LeftRight] bEnabled: the left and right attack movesets. Off, the OAR Left/Right submods never
        // pick (global FH_LeftRightAttacks, Forms::ApplySettings).
        bool  leftRight       = false;
        // [NPC] bMovesets: NPCs use the movesets. Off, the OAR submods pick for the player only
        // (global FH_NPCMovesets, Forms::ApplySettings).
        bool  npcMovesets     = true;
        // [Dodge] fStaminaCost: the stamina FH_Dodge takes (DodgeSystem), and the stamina the Left/Right
        // submods ask for (global FH_DodgeStaminaCost). 0 = no cost.
        float dodgeStaminaCost = 10.0F;
        // [Effects] the macros' visuals (Macros) and the power attack sound (Forms::ApplySettings).
        bool  powerAttackGlow  = true;   // bPowerAttackGlow: $FHFX, $FHFX_Body/_Foot_R/_Foot_L/_LHand, $FHFX_Shield
        bool  dust             = true;   // bDust: $FMelee_Dust, $FMelee_GDust, $FMelee_GDust2
        bool  powerAttackSound = true;   // bPowerAttackSound: SoundPlay.FHPSound

        bool  debugLog        = false;   // [Debug] bDebugLog
    };

    // One row per setting, for the INI and the settings page (Menu) alike.
    struct Item {
        std::variant<bool Values::*, float Values::*> value;
        const char*                                   section;
        const char*                                   key;
        const char*                                   group;  // the page's heading above this row, or nullptr
        const char*                                   label;
        const char*                                   help;
        float                                         min = 0.0F;  // a number's range, and the slider's end
        float                                         max = 0.0F;
        float                                         sliderMax = 0.0F;
        const char*                                   format = nullptr;
    };
    [[nodiscard]] std::span<const Item> Items();

    [[nodiscard]] const Values& Get();
    void                        Load();  // kDataLoaded

    // From the settings page, on the main thread. Forms::ApplySettings passes a change on to the records.
    void Set(const Item& a_item, std::variant<bool, float> a_value);
    void Save();
}
