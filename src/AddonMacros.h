#pragma once

// Macros an add-on moveset brings (docs/애드온-검토-2026-11-28.md 4, user decision 2).
//
// The built-in table (Macros.cpp) knows the main mod's macros and forms only. An add-on puts its own in
// Data\SKSE\Plugins\ForHonorInSkyrim\<add-on>.ini, section [Macros]:
//
//   name = kind | plugin:form, plugin:form ... [| stamina=N|all, magicka=N|all]
//
//   aimed  each spell is cast forward from the actor, no target (Payload Interpreter's @CAST with
//          self-targeting 0); the stamina and magicka are spent when the macro runs ("all" = all of it)
//   parry  a swing like $Parry_Stagger (HitResponses::ArmSwing): when the actor's hit lands, the first spell
//          right after a parry (its iFH_ParryHit is not 0), else the main mod's plain HitPush
//
// A built-in macro of the same name wins. Read once at kDataLoaded; every line is logged with what it resolved
// to, and a line whose plugin is not loaded is skipped with a warning.
namespace FHIS::AddonMacros {
    enum class Kind : std::uint8_t { kAimed, kParry };

    struct Macro {
        std::string             name;            // after "$"
        Kind                    kind = Kind::kAimed;
        std::vector<RE::FormID> spells;          // full FormIDs
        float                   stamina = 0.0F;  // < 0 = all of it
        float                   magicka = 0.0F;
        std::string             file;            // the INI it came from, for the log
    };

    void Load();

    // The add-on macro named a_name, or nullptr. The pointer stays valid for the session.
    [[nodiscard]] const Macro* Find(std::string_view a_name);
}
