# MHGURecomp Magnet Spike + Tonfa

An unofficial fan mod that adds two Monster Hunter Frontier weapons to **Monster Hunter Generations Ultimate
(1.4.0)** on the official **Windows MHGURecomp 0.18.0**, using its built-in mod loader:

- **Magnet Spike**: its own smithy category with 136 weapon families, Cutting and Impact forms, Magnetise and the
  Magnetic Pin.
- **Tonfa** (new in v0.2.0-beta.1): the Frontier Tonfa with its Extreme-style move set, its own smithy category and
  124 weapon families.

Both weapons ship together in one mod folder, `Magnet-Spike`.

**Latest release: v0.3.0-beta.1.** Download `Magnet-Spike-Tonfa-v0.2.0-beta.1.zip` from the Releases page.
If you downloaded v0.2.0-beta.1 before the camera fix (see the release notes), download it again and replace
the folder: the earlier zip did not let you turn the camera during Tonfa attacks.

## Install

1. Close MHGURecomp and **back up your save folder**.
2. Extract the zip and put the `Magnet-Spike` folder into MHGURecomp's `mods` folder. If you have an older
   `Magnet-Spike` folder, move it out of `mods` first, so only one copy is enabled.
3. Start the game.

Updating from Magnet Spike v0.1.0-beta.7.5 or earlier: replace the folder as above. Existing Magnet Spike weapons
need no recrafting and your save is not changed by the update.

**Before you uninstall:** the unmodded game cannot read Magnet Spike or Tonfa equipment. Restore your pre-mod save
backup, or equip a vanilla weapon, clear saved equipment sets, sell all Magnet Spikes and Tonfas and save *before*
removing the mod. See [INSTALL.md](INSTALL.md).

## The Tonfa

A fast, blunt weapon with a pair of pile-bunker tonfas, ported from Frontier with its moves, effects and sounds.
SWITCH CONTROLLER
| Action | Input (Switch labels) |
|---|---|
| Combos | `X` / `A` chains |
| Short mode / Long mode | `R+A` / `R+X` |
| Step | `B` + direction |
| EX Evade (uses one EX bar) | `R+Y` (stick centred = forward) |
| Charge attack | hold `X`, release; tap `R` while holding to arm an EX release |
| Jump / aerial combos | `R+B`, then `X` in the air |
| Guard | hold `R` |
| Ryuki Finisher | `X+A` |
| Sengoku Kenbu, ending in the Kaihou boom | `R+X+A` |
| Sheathe | `Y` |

- **Short mode** fills your gauges faster; **Long mode** extends the piles for more reach and adds stun (KO).
- **Combo and EX gauges** are shown under the sharpness bar. Keeping the Combo gauge up raises your attack.
- **Ryuki:** hits build Ryuki charge on a large monster's head, body and tail; the Finisher bursts every charged
  part for a share of the monster's health.
- **Kaihou:** Sengoku Kenbu ends in a delayed boom that grows with the number of Kenbu hits.

Full controls for both weapons: [CONTROLS.md](CONTROLS.md).

## Tonfa smithy

- A new **Tonfa** category on page 3 of Forge Weapons, next to Magnet Spike.
- 124 weapon families in normal-looking MHGU upgrade trees, crafted and upgraded with normal MHGU materials and
  zenny. Their stats are balanced against matching MHGU Dual Blades.
- Every family has one name (from Frontier, with English names for the Japanese-only ones) and an original
  description.
- Sorting the equipment box puts Tonfas with the other weapons, before armor.

## Known limits of this version

- **80 Tonfa families are not in this version.** 49 of them need Frontier's second weapon animation set, and 31
  can only be reached by upgrading from those. They will return in a later update, in their original places.
- **Multiplayer is untested.** Known gaps: Short / Long mode can go out of sync after an area change or a late
  join, the Combo / EX gauges are not shared, and other players do not see your Ryuki burst or Kaihou boom. Everyone
  in a hunt needs the same mod version.
- The Tonfa's Unsheathed Dash (and the dash attacks, dash jump and dash sheathe) is switched off in this version.
- Guard Points and Guard Up were only verified offline; normal held guard was tested in game.
- Tested on Windows MHGURecomp 0.18.0 only (no emulators, no Switch hardware).

## Planned

- A Tonfa balance pass, so its damage sits with the other MHGU melee weapons, at the lower end like Magnet Spike.
- The 80 remaining Tonfa families with the second animation set.

## Documentation

- [INSTALL.md](INSTALL.md): install, update and safe uninstall
- [CONTROLS.md](CONTROLS.md): controls for both weapons
- [RELEASE_NOTES.md](RELEASE_NOTES.md): what changed in each release, validation and known limits
- [COMPATIBILITY.md](COMPATIBILITY.md): runtime, saves and multiplayer notes
- [BUILDING.md](BUILDING.md): building the mod from source

The source archive on the Releases page contains no game assets, game audio, game executables, saves or test
captures.

## License

The code is licensed under GPL-3.0-or-later; see [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Monster Hunter, its content, weapon designs, models,
animations, effects and sounds belong to Capcom and are not covered by the code license. This is an unofficial fan
mod and is not affiliated with Capcom.
