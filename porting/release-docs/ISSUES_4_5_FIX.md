# Issues #4 and #5 fixes — v0.1.0-beta.4

This document records the binary root causes, code/asset changes, and verification for the three bugs
resolved in v0.1.0-beta.4:

1. **Issue #4 (Part A):** Duplicate glowing magnetic marker effects remaining stuck in mid-air.
2. **Issue #4 (Part B):** Missing Magnet Spike weapon icon in non-English languages (e.g. Spanish) and
   incompatibility with HD UI texture packs.
3. **Issue #5:** Marker Shot Gun model (`ms_gun`) hovering permanently above the weapon after firing.

---

## 1. Duplicate floating magnetic marker effects (Issue #4A)

### Symptom
After sticking a Magnet Marker onto a monster, additional glowing purple/white marker orbs appeared and
remained floating in mid-air around the arena — especially after ~5 seconds or during rapid monster
movement, Attraction, and Repulsion.

### Binary root cause (two compounding mechanisms)
Disassembling `gu_main` and inspecting live `uMHProofEffect` proxies (`vtable 0x1931578`) and child
`uEff` units (`vtable 0x19317dc`) during Beta 3 live reproduction (`runs/b3_dup_orbs2`) proved two causes:

1. **GU's 5-second unattached-proxy timeout orphans long-lived `uEff` particles:**
   - When `post_at()` posts a world-positioned effect (`[proxy + 0x140] == 0`), `uMHProofEffect` start
     (`0x42688..0x426b0`) sets `[proxy + 0x1a0] |= 4` and `[proxy + 0x1a8] = 300.0f` (`5 s` at `60 fps`).
   - Once `[proxy + 0x1ac]` reaches `300.0f` (`0x433fc`), `PROXY_VT[+0x40]` (`0x43440 -> 0x329880`) invokes
     `PROXY_VT[+0xa0]` (`uEff[+0x128]`, stop-emission only — NOT kill) and destroys the proxy.
   - Because `ms_fc5_00e` (`PEL 3480`) has a `37,856-50,880` frame (`10-14 min`) `uEff` lifetime, its
     child `uEff` stayed **`alive: true, unit_state: 2, live_particles: 5`** permanently in mid-air while
     `fx_follow()` noticed the dead proxy (`ended by itself`) and immediately re-posted a new orb.
2. **Stopping a newly-spawned proxy while its child `uEff` is still in `unit_state == 0` is a no-op:**
   - `MS_EFX_STOP(proxy, 1)` (`0x32a400 -> 0x32a258 -> uEff[+0x40]` at `0x43f70`) checks
     `(unit_state - 1) <= 1` at `0x43fd8`.
   - If `fx_follow()` detected large monster/bone motion and immediately re-posted on tick 0/1, stopping
     the previous proxy before its child `uEff` left `unit_state == 0` did nothing — leaving both the
     `uEff` alive and the proxy stuck in `state = 2` for up to `1800` frames (`30 s`).

### Fix (`weapons/magnet_spike/module/ms_act.c`)
- **Keep active tracking proxies alive past 5 s:** `fx_follow()` resets `FIELD(float, c->h[j], 0x1ac) = 0.0f`
  each tick while the carrier is actively tracking its target, so GU's 300-frame unattached timeout never
  triggers mid-fight.
- **Deferred kill queue for `unit_state == 0` children:** Added `s_fx_kill[16]`, `fx_child_pending()`,
  `fx_kill_defer()`, and `fx_kill_tick()` (called from `tick()`). Whenever `fx_stop()` encounters a proxy
  whose child `uEff` is still in `unit_state == 0`, it queues the handle (keeping `+0x1ac = 0.0f`) and
  re-issues `MS_EFX_STOP(h, 1)` as soon as `unit_state` transitions to `1`/`2` on the next update.
- **2-tick repost hysteresis:** `fx_follow()` gates `moved: re-posted` on `c->age >= 2.0f` ticks while
  continuing smooth `MS_EFX_SET_POS` updates every frame, preventing 1-tick proxy thrashing during rapid
  motion, Attraction, and Repulsion.

---

## 2. Missing weapon icon in non-English languages & HD UI conflict (Issue #4B)

### Symptom
Players running MHGU in Spanish (`spa`) or any other non-English language saw a blank space where the
Magnet Spike weapon icon should appear (party HUD, Equipment/Status screens, Smithy). Beta 3 only
overrode `romfs/nativeNX/eng/arc/resident_eng.arc`, which also conflicted with HD UI texture packs.

### Root cause
MHGU stores localized copies of `HD_cmn_icon_GSM_NOMIP` inside seven separate per-language archives
(`chS`, `chT`, `eng`, `fre`, `ger`, `ita`, `spa`). All 7 vanilla atlases have identical empty cells at
`(184, 48, 16)` (small icon, `32x32` at `2x` base `512x1024`) and `(208, 32, 24)` (large icon, `48x48`
at `2x`).

### Fix (`porting/module/icon_tex.c`, `porting/hook_codegen.py`, `porting/build_module.py`)
- Hooked `ms_local_icon_tex` at `0xb518a0` in `rTexture::load` (right after decompression into the Tegra
  X1 block-linear pixel buffer and immediately before GPU upload at `0xb09098`).
- Matches any texture whose path contains `HD_cmn_icon_GSM_NOMIP`, checks RGBA8 format (`buf_size ==
  w * h * 4`) and aspect (`h == w * 2`, `w == 256 * scale` for `scale` in `1..8`), and paints the two
  Magnet Spike cells directly in Tegra X1 block-linear (`16B x 8` GOB, `gob_y_bits = 4`) layout using
  embedded `32x32` and `48x48` 2-bit bitmaps (`0 = transparent`, `1 = black outline`, `2 = red fill`,
  `3 = white highlight`).
- Checks each target cell before painting: if any pixel already has `alpha > 8` (for example, a custom
  HD UI texture pack that already includes a Magnet Spike icon), that cell is left untouched.
- Removed `romfs/nativeNX/eng/arc/resident_eng.arc` from the mod payload (~1.8 MB smaller, zero Capcom
  UI archive redistribution, zero HD UI archive conflict).

---

## 3. Marker Shot Gun model hovering permanently after firing (Issue #5)

### Symptom
After firing a Magnet Marker and returning to neutral, the cylindrical marker-shot hand piece
(`effect\pl\w05\ms_gun`, PEL `3415`) stayed hovering above the Magnet Spike indefinitely.

### Binary root cause
In `gu_main`, `Gen[+0x28]` (`0xa59a40`) copies `EM17[+0x0c] & 1` into generator flags bit 28
(`[r4, #0x40]`), which makes the emitter loop forever until `Gen[+0x2c]` (`0xaecb10: bfc r2, #0x1c, #1`)
explicitly clears it. Inspecting every EFL in `w05.arc` revealed that `effect\pl\w05\ms_gun` was the
**only** EFL with `EM17[+0x0c] == 1` — because `msgun.py` (`build_efl`) copied its `EM17` header from
`MODEL_TEMPLATE` (`cm123_041[0]`, `+0x0c = 1`) instead of `mhffx2gu.TEMPLATE` (`em001_00_500[0]`,
`+0x0c = 0`).

### Fix (`weapons/magnet_spike/tools/msgun.py` + `romfs/nativeNX/arc/player/quest/w05.arc`)
- Updated `msgun.py` (`build_efl`) to take `EM17` from `mhffx2gu.TEMPLATE` (`+0x0c = 0x00000000`, one-shot).
- Patched `effect\pl\w05\ms_gun` inside `w05.arc`: literally **1 byte** changed (`offset 604: 0x01 ->
  0x00`); all `383` other entries in `w05.arc` (including all 40 Beta 3 upscaled Frontier weapon sound
  waves) are 100% bit-for-bit identical to beta.3.

---

## Verification summary

- **Compiled ARM32 regression suites (Unicorn):**
  - `porting/test_marker_carrier.py`: **9/9 passed** (timeout reset, deferred kill across `unit_state 0 -> 1/2`,
    2-tick repost gate).
  - `porting/test_icon_tex.py`: **34/34 passed** (all 7 real vanilla language atlases `chS`/`chT`/`eng`/`fre`/
    `ger`/`ita`/`spa`, `4x` `1024x2048` HD UI scale, custom icon preservation, non-icon/BC3 rejection).
  - `porting/test_gun_efl.py`: **6/6 passed** (`w05.arc` `ms_gun` `EM17[+0x0c] == 0`, generator output,
    single-byte delta vs beta.3).
  - Full regression comparison (`beta4-test` vs `base-beta3`): **34/41 passed** vs **31/38**, **0**
    regressions across all 38 shared scripts (including `test_effect_area.py` `58/58`).
- **3x clean-room determinism:** `final-beta4-a`, `final-beta4-b`, and `final-beta4-c` built byte-identical
  `exefs/subsdk1`, `.ips`, and all 55 payload files.
- **Live native MHGURecomp tests (muted, disposable save copies, source saves unchanged):**
  - Official MHGURecomp 0.18.0 (`MHGU_LANG=es` Spanish boot): painted both `spa` and `eng`
    `HD_cmn_icon_GSM_NOMIP` (`2/2 cells` each), gun spawned on shot and despawned cleanly in neutral
    (`alive: false`), zero fatals.
  - Held-monster Volvidon combat + Attraction (`act 58`) + Repulsion (`act 66`): marker survived >10 s past
    5 s timeout, zero `ended by itself` reposts, old `uEff`s freed (`alive: false`), visual confirmation of
    single clean orb and zero hovering gun.
  - Beta 2 area-change regression (`camp -> Area 1`): camp shot gun despawned cleanly, Area 1 marker hit on
    attempt 0 with `area_0x1a4 == [1]` and `visible_0x18c == [1]`.
