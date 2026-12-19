# For Honor in Skyrim

**Version 2.0.1** · [한국어](README.md)

An MCO moveset that brings the combat moves of the For Honor heroes to every melee weapon in Skyrim. The player and NPCs use the same movesets and the same parry.

From 2.0 the mod runs as an SKSE plugin (`ForHonorInSkyrim.dll`) with no Papyrus scripts. Payload Interpreter is no longer needed. With NBTP - MCO, behavior tools (Nemesis, Pandora) and SCAR are not needed either.

## Requirements

- SKSE
- Address Library for SKSE Plugins
- [Animation Injector](https://www.nexusmods.com/skyrimspecialedition/mods/197945) **1.1.9 or later** (and its requirements)
- Open Animation Replacer
- [Animation Motion Revolution](https://www.nexusmods.com/skyrimspecialedition/mods/50258)
- A mod that plays MCO attacks, one of these
  - **NBTP - MCO** 1.0.0 or later (recommended): either NBTP - AMCO or NBTP - ADXP. No behavior tool is needed, and NPCs chain combos without SCAR
  - Attack - MCO: needs its behavior patch (Nemesis or Pandora) and MCO Universal Support. NPCs do not chain combos, because these movesets have no SCAR data
- Optional: Precision (the mod carries attack collision settings for it)
- Optional: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) (a menu that changes the settings in game)

No longer needed: Payload Interpreter, Behavior Data Injector, Dynamic Animation Casting, dTry's Key Utils, SkyUI (no MCM).

## Installation

1. If you used 1.x, remove it first.
2. Install this mod and its requirements.
3. With NBTP - MCO, turn off MCO in Nemesis or Pandora and run it again. If you no longer use a behavior tool, remove its output.
4. With Attack - MCO, turn on MCO in Nemesis or Pandora and run it.

Saves from 1.x can be continued. The spells and perks that 1.x left on the player are removed on load.

## Movesets

The weapon you hold picks the hero's moveset.

| Weapon | Hero |
|---|---|
| Fists | Brawler |
| One-handed sword | Centurion |
| Sword + shield | Warlord |
| Sword + dagger | Peacekeeper |
| Sword + one-handed weapon | Aramusha |
| Katana | Orochi |
| War axe / + shield | Varangian Guard |
| Mace / + shield | Afeera |
| Dual axes or maces | Berserker |
| Dagger / + shield / dual | Nu Xia |
| Greatsword | Warden |
| Battleaxe | Raider |
| Warhammer | Jormungandr |

Weapons with a weapon type keyword such as spear, rapier or halberd are left out (the katana is picked by its `WeapTypeKatana` keyword).

- **Directional movesets**: the movement key held when an attack starts (forward, left, right, back) picks a different combo. Left and right are dodge attacks, off by default and turned on in the settings. They take stamina
- **Combo branches**: some attacks branch into another chain when you follow up quickly

## Combat

- **Parry**: blocking during the parry part of an attack counterattacks on its own and gives stamina back. Sparks fly toward the attacker
- **Counter**: blocking during the block part of an attack turns the attack you are making into the counter
- **Follow-up**: right after a parry or a heavy stagger knocks an enemy off balance, a power attack becomes a finisher. The player keeps facing that enemy until the follow-up lands
- **Directional stagger**: the stagger follows the direction of the hit
- **Dodge**: brief invulnerability during dodge moves
- **Hit stop**: a short freeze when a parry or dodge succeeds
- **Power attack effects**: weapon glow, sound and dust

## Settings

`SKSE\Plugins\ForHonorInSkyrim.ini`

With SKSE Menu Framework, the settings are also in its menu under `For Honor in Skyrim` > `Settings`. A change applies at once and is saved to the INI.

| Key | Default | Meaning |
|---|---|---|
| `[HitStop] bEnabled` | true | Turn the hit stop on |
| `[HitStop] fFactor` | 0.05 | Game speed during the stop (smaller is harder) |
| `[HitStop] fSeconds` | 0.12 | Length of the stop in real seconds |
| `[LeftRight] bEnabled` | false | Turn on Dodge (attacking while moving left or right) |
| `[NPC] bMovesets` | true | NPCs use the movesets. false = the player only, and NPCs, followers included, need another MCO moveset. Without one they T-pose when they attack |
| `[Dodge] fStaminaCost` | 10 | Stamina a dodge attack takes and needs. 0 = no cost |
| `[Effects] bPowerAttackGlow` | true | Weapon, body and shield glow on power attacks |
| `[Effects] bDust` | true | Dust from attacks and follow-ups |
| `[Effects] bPowerAttackSound` | true | Power attack sound effect |
| `[Debug] bDebugLog` | false | Write what the plugin decides to `ForHonorInSkyrim.log` |

## Compatibility

- Not for use with BFCO
- The add-ons (Kyoshin, Highlander, Black Prior, Lawbringer, Nobushi) need their 2.0.1 versions

## License

`ForHonorInSkyrim.dll` is free software under the GNU GPL 3.0. The license and the notices of the libraries it uses are in `LICENSE.txt` and `THIRD_PARTY_NOTICES.txt`.

## Building

[BUILDING.md](BUILDING.md)
