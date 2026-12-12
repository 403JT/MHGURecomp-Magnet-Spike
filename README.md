# MHGURecomp Magnet Spike + Tonfa — v0.4.3

This release adds regular Tonfa swing trails, fixes a colour-atlas/specular-slot error in converted effects, and wires Ryuki effects. Damage, controls, item IDs and recipes are unchanged from v0.4.2. Remaining gaps are listed below.

## Install

Use `Magnet-Spike-Tonfa-v0.4.3.zip` with MHGU 1.4.0 and Windows x64 MHGURecomp 0.18.0. Close the game, back up your save, replace the old `mods/Magnet-Spike` folder with the extracted folder, and restart. Read `INSTALL.md` before uninstalling: vanilla MHGU cannot safely read equipped or stored Tonfa/Magnet Spike items.

Tonfa is the 16th weapon category on forge page3. There are 124 enabled Tonfa families; 80 requiring the second animation bank stay disabled. Magnet Spike remains available alongside it. Controls are in `CONTROLS.md`; EX Evade is `ZR` under Control Type1.

## What is new in v0.4.3

- Swing trails on regular Tonfa attacks: 88 arcs over 41 motion slots show a pale grey-white crescent at the swing frame. Watched live on action 14 (X) only; the other arcs use the same mechanism but were not individually watched. Frontier uses a pale-green ribbon; ours is the Great Sword crescent without tint. It stays where it was posted for about 25 frames instead of following the hunter.

- Colour fix for converted Model-unit effects, including the black shards, blue swirl, black sphere and blue lightning: 19 effect materials had their specular slot bound to the colour atlas.

- Ryuki effects wired: green/yellow/red hit buildup, finisher contact, ready pulse, lock-on, countdown pulse and detonate.

- Technical: seven of ten IPS patch files differ from v0.4.2 by accepted relocations only: 75 relocated words at 15 existing sites. The 102 hooks and 188 records are unchanged; no sites were added or removed and no record lengths changed.

## Known gaps

- Sounds were not added. Tonfa attacks have no hunter voice, footsteps, armour foley or system SE; only weapon cues play. MSS operations remain untraced and the test harness is muted.

- Ryuki Head/Body/Tail proc visuals and mechanics are absent.

- Hand auras have not been seen in game.

- Frontier effect features are not converted: F emitters, colour flag 0x40, mesh flipbooks and rotation curves. The 27 mesh animations are frozen to their first keyframe.

- Charge, EX release and aerial ki blast have not been played live as complete moves.

- Magnet Spike has the same specular colour bug. It is not fixed in this release; its effects live in ms-balance-pass.

- Connected multiplayer and split screen remain untested. The 80 families requiring the second auxiliary animation bank remain disabled.

## Validation and evidence

Generation47: 102 hooks /188 records. Three fresh release builds reproduce the committed module/IPS pins. The published gate passed 170 unchanged contracts plus4 VFX3 tests, all5 layer checks and332 verification checks. The release validation records the extracted-zip live checks and save/item compatibility proof. The swing-arc contact sheet is in `evidence/swing-arcs-sheet.png` beside the release files and inside the mod zip after live verification.

## Documentation and licence

Read `INSTALL.md`, `COMPATIBILITY.md`, `CONTROLS.md`, `DETAILS.md` and `RELEASE_NOTES.md`. Source is in `Magnet-Spike-Tonfa-v0.4.3-source.zip`; licence and third-party notices are included.
