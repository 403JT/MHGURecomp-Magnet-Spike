# Compatibility — Magnet Spike + Tonfa v0.4.3

- **Game:** Monster Hunter Generations Ultimate **1.4.0** (title `0100770008DD8000`,
  executable build ID `FB08F1D20FD1204FE7070672777F869B`), English primary text (runtime
  weapon icons cover all 7 game languages).
- **Target runtime:** Official **Windows x64 MHGURecomp 0.18.0** using its built-in
  `mods/Magnet-Spike/exefs` and `romfs` loader. No modified executable or external launcher
  is required.
- **Unsupported targets:** Switch emulators, Switch hardware, other game versions, operating
  systems other than Windows x64, and MHGURecomp versions other than 0.18.0 are outside the
  tested target. (A player running MHGURecomp 0.18.3 reported the Magnet Spike T-pose bug that
  v0.4.1 fixed; the fix was verified on 0.18.0 only.)
- **Mod conflicts:** Enable only one `Magnet-Spike` package. Any other mod providing
  `exefs/subsdk1`, another custom weapon type, or overlapping IPS offsets will conflict. No
  combination with third-party mods is certified.

## Save compatibility & safe uninstall

- **Updating from v0.4.2 or earlier:** Replace the `Magnet-Spike` folder in `mods/`. No weapon needs recrafting. All204 Tonfa base rows,1552 level rows,124 enabled/80 disabled IDs,58 create/842 upgrade recipes and136 Magnet Spike families are unchanged from v0.4.2. 193/194 RomFS files match; only the Tonfa effects ARC changes (19 materials and the PEL). The release IPS has11 accepted relocated words at existing sites, without new sites or record-length changes.
- **Old Tonfa prototype test-kit saves:** The prototype *Faial Vishna* item `(12, 137)`
  continues to work; it is never handed out to new saves and is not automatically converted.
- **Disabled Tonfa families (80 of 204):** Families requiring Frontier's second animation
  set (`w11t1`) and their dependents are disabled in the smithy, absent from create/upgrade
  lists, and rejected on direct equip (`80/80` verified offline).
- **Removing the mod (IMPORTANT):** Vanilla MHGU 1.4.0 has no handlers for Magnet Spike
  (type 12) or Tonfa (type 25). Offline execution of unpatched MHGU 1.4.0 confirms:
  - Quest hunter factory (`0x275b18`) returns `NULL` for `mClass = 5` (guaranteed crash if a
    Magnet Spike or Tonfa is equipped).
  - Equipment info lookup (`0x13f03c`) returns `NULL` for type 25, and equipment-slot /
    transform / icon tables read out-of-bounds memory (type 25 maps into Chest armor at
    `0xdae68`).
  - **Safe uninstall:** Restore a **pre-mod save backup**, or while the mod is still enabled,
    equip a vanilla weapon, clear registered Equipment Sets referencing Magnet Spike/Tonfa,
    sell every Magnet Spike and Tonfa at the armory, save, and only then remove the mod.

## Multiplayer status (UNTESTED)

- Connected multiplayer and split screen were **not** live-tested for this release.
- Basic remote-hunter safety guards are present, but known sync gaps remain (from
  `research/MP1-readiness.md`):
  - Short/Long mode is not synced across area transitions or late joins.
  - Combo Gauge, EX Gauge, and EX-evade buff are not networked (affects damage under
    `LagCompensation=Off` or on small monsters).
  - Ryuki buildup/burst, Kaihou boom, and Kyomei do not sync to remote hunters.
  - Unmodded (vanilla) or older MS-only peers **cannot** spawn a Tonfa hunter (`NULL`
    factory / `NULL` base row). Every player in a multiplayer hub must run the same release.

See [INSTALL.md](INSTALL.md), [RELEASE_NOTES.md](RELEASE_NOTES.md), and
`release-validation.json` for exact validation scope and payload hashes.
