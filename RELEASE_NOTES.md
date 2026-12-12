# Magnet Spike + Tonfa — v0.4.3

## What is new in v0.4.3

- Swing trails on regular Tonfa attacks: 88 arcs over 41 motion slots show a pale grey-white crescent at the swing frame. Watched live on action 14 (X) only; the other arcs use the same mechanism but were not individually watched. Frontier uses a pale-green ribbon; ours is the Great Sword crescent without tint. It stays where it was posted for about 25 frames instead of following the hunter.

- Colour fix for converted Model-unit effects, including the black shards, blue swirl, black sphere and blue lightning: 19 effect materials had their specular slot bound to the colour atlas.

- Ryuki effects wired: green/yellow/red hit buildup, finisher contact, ready pulse, lock-on, countdown pulse and detonate.

- Technical: seven of ten IPS patch files differ from v0.4.2 by accepted relocations only: 75 relocated words at 15 existing sites. The 102 hooks and 188 records are unchanged; no sites were added or removed and no record lengths changed.

## Validation

- Published generation **47**, snapshot `b36a2daa63387fe2d713e62b39a9d3f843e9003e323a0311c95d7f5e10212804`: five source files and one ARC changed from v0.4.2; 102 hooks / 188 records, zero new sites.
- Release payload: 196 files, three fresh packaging builds equal the committed generation-47 pins.
  - subsdk1: `262a4d0a64bf0443bd1c1d5fdd8e6dea49543cd02206369878e0d4472940cf83`
  - IPS: `3fc644df8d3f71e5b96773153740b61aa505302c86e8fd0a866ed4c9e2839e3d` (11 accepted relocated words; all sites/lengths unchanged).
- Offline gate: 170 unchanged contracts + 4 VFX3 contracts = 174 passed; 5/5 layer tests; 332/332 verification checks passed; no Magnet Spike regressions.
- Save/item compatibility: 204 base rows, 1552 complete non-vtable level rows, 124 enabled/80 disabled IDs, 58 create/842 upgrade recipes unchanged; 193/194 RomFS files unchanged.
- Extracted-zip live checks (muted, disposable saves):
  - Kenbu/Kaihou: PASS (r043b-kenbu-elz-a2),057->125->058 and124-damage burst, 38 logged hits, noFATAL.
  - HUD/EX: PASS (r043b-hud-ex-a1), both ZR evades, EX drops4.81->3.96 and3.99->3.14; Combo unchanged by evades and emptied only by its timer.
  - ledge: PASS (r043-q721-ledge), exit0/noFATAL, source save/data unchanged, game closed and cache removed.
  - ms313-town: PASS (r043-ms313-town), exit0/noFATAL, source save/data unchanged, game closed and cache removed.
  - ms313-q404: PASS (r043-ms313-q404), exit0/noFATAL, source save/data unchanged, game closed and cache removed.
  - msctrl-q404: PASS (r043b-msctrl-q404-a1), exit0/noFATAL, source save/data unchanged, game closed and cache removed.
  - Swing arcs: PASS (r043b-swing-arcs-a1), gold save/quest404, no dummy; pale grey crescent visible beside hunter in x01/x11/x21/x31. MotionFX0->8, lastPEL3020, proxy_cap_drops0 and pel_null_drops0. Only action14/X individually watched.
- Sound, effect and live-coverage limits are listed explicitly under Known gaps below.

## Known gaps

- Sounds were not added. Tonfa attacks have no hunter voice, footsteps, armour foley or system SE; only weapon cues play. MSS operations remain untraced and the test harness is muted.

- Ryuki Head/Body/Tail proc visuals and mechanics are absent.

- Hand auras have not been seen in game.

- Frontier effect features are not converted: F emitters, colour flag 0x40, mesh flipbooks and rotation curves. The 27 mesh animations are frozen to their first keyframe.

- Charge, EX release and aerial ki blast have not been played live as complete moves.

- Magnet Spike has the same specular colour bug. It is not fixed in this release; its effects live in ms-balance-pass.

- Connected multiplayer and split screen remain untested. The 80 families requiring the second auxiliary animation bank remain disabled.

Install/update and safe-uninstall instructions are in `INSTALL.md`.
