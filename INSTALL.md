# Install Magnet Spike + Tonfa — v0.4.3

## Before installing

1. Close **MHGURecomp**.
2. **Back up your entire save folder.** On Windows the default location is
   `%APPDATA%\MHGURecomp\save\`. A custom **Save folder** setting takes precedence.
   Keep the backup outside the live save folder and label it as a pre-mod backup.
3. Use your own **MHGU 1.4.0** game data (English primary text; runtime weapon icons
   support all 7 languages). Confirm runtime details in `COMPATIBILITY.md`.
4. Disable other mods before testing. Another mod providing `exefs/subsdk1`, another
   new-weapon implementation, or overlapping executable patches will conflict. No
   third-party mod combination is certified.

## Install

1. Download **`Magnet-Spike-Tonfa-v0.4.3.zip`**.
2. Extract it and copy its **`Magnet-Spike`** folder into MHGURecomp's `mods` folder:

   ```text
   MHGURecomp/
     mhgurecomp.exe
     mods/
       Magnet-Spike/
         exefs/
           subsdk1
           FB08F1D20FD1204FE7070672777F869B.ips
         romfs/
         README.md
         INSTALL.md
         CONTROLS.md
         COMPATIBILITY.md
         RELEASE_NOTES.md
         LICENSE
         THIRD_PARTY_NOTICES.md
   ```

3. Open MHGURecomp, enable **`Magnet-Spike`** in the Mods settings if needed, save,
   and restart the game.
4. Load your hunter and visit the smithy:
   - **Magnet Spike** is on weapon-category page 3 (15th category).
   - **Tonfa** is right next to it on weapon-category page 3 (16th category), with
     124 craftable/upgradeable weapon families in this release.

Do not copy anything into `data/exefs` or `data/romfs`. Keep the base game files
untouched.

## Updating from v0.4.2 (or v0.4.1 / or v0.4.0-beta.1 / v0.3.0-beta.1 / v0.2.0-beta.1 / v0.1.0-beta.7.5)

1. Close MHGURecomp and make a fresh backup of your save folder.
2. Move your old `mods/Magnet-Spike` folder out of `mods/`.
3. Copy the new `Magnet-Spike` folder from `Magnet-Spike-Tonfa-v0.4.3.zip`
   into `mods/` (keep only one copy enabled) and restart.

- **Saves are unchanged and no weapon needs recrafting.** All 204 Tonfa type-25 family
  rows and item IDs, all 124 enabled / 80 disabled family IDs, all 58 forge and 842
  upgrade recipes, and all 136 Magnet Spike weapon families keep their exact IDs and
  models from earlier releases (the weapon, item and recipe data are identical to
  v0.4.1); existing Tonfas pick up the new effects without recrafting. Damage and item stats remain unchanged from v0.4.2.
- **Controls are unchanged from v0.4.2:** EX Evade is `ZR` (see `CONTROLS.md`).
- **Old Tonfa test-kit saves** containing the prototype *Faial Vishna* item `(12, 137)`
  keep working as before; the prototype is never handed out to new saves and is not
  converted automatically.

## Safe uninstall / rollback (read before removing the mod!)

Both **Magnet Spike** (equipment type 12) and **Tonfa** (equipment type 25) add
equipment rows that **vanilla MHGU 1.4.0 cannot read**:

- **If a Tonfa or Magnet Spike is equipped when you launch without the mod:**
  vanilla MHGU's quest hunter factory (`mClass = 5`) returns `NULL`, and weapon
  equipment lookups return `NULL` or read out-of-bounds table slots (vanilla reads
  Chest armor for type 25). **The game will crash or fail to load the hunter.**
- **If Tonfas remain in your Equipment Box when you launch without the mod:**
  vanilla MHGU returns `NULL` for type-25 equipment info (`0x13f03c`) and reads
  out-of-bounds transform/icon tables. Viewing, hovering, sorting, or opening status
  or smithy preview on those rows is unsafe.

**Supported removal paths:**
1. **Safest (recommended):** Close MHGURecomp, remove `mods/Magnet-Spike`, and restore
   your **pre-mod save backup** before launching again.
2. **If you want to keep later progress before uninstalling:** While the mod is still
   enabled, equip a vanilla MHGU weapon, overwrite/clear any registered Equipment
   Sets that reference a Magnet Spike or Tonfa, **sell every Magnet Spike and Tonfa**
   from your Equipment Box (at the armory), save your game, close MHGURecomp, and
   only then remove `mods/Magnet-Spike`. *(Note: selling a crafted Tonfa was
   live-verified; full post-sale vanilla save migration has been analyzed offline
   only — keep a save backup before attempting it.)*

## Troubleshooting

- If Magnet Spike or Tonfa does not appear at the smithy, check for an extra nested
  `Magnet-Spike/Magnet-Spike/` folder, confirm the mod is enabled, restart, and check
  `log.txt` for `[mods]` lines.
- Confirm you are running **MHGU 1.4.0** (build ID `FB08F1D20FD1204FE7070672777F869B`)
  on **Windows MHGURecomp 0.18.0**.
