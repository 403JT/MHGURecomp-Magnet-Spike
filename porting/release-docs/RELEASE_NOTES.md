# Magnet Spike v0.1.0-beta.4 — fixes for duplicate marker effects, multi-language weapon icon, and hovering marker gun

Bug-fix release for **MHGU 1.4.0** on official **Windows MHGURecomp 0.18.0**, using its built-in mod
loader. It builds on v0.1.0-beta.3 (keeping all 40 upscaled 48 kHz weapon sounds, the effect-area fix, the 13
weapon-name corrections, Glaive-style aim, and animation-length fixes) and resolves GitHub Issues
**#4** and **#5**. Install this package in place of beta.3.

## Fixed

- **Duplicate floating magnetic marker effects (Issue #4).** Multiple glowing purple/white magnetic
  marker orbs could remain stuck floating in mid-air around the monster, especially after ~5 seconds or
  during rapid monster movement, Attraction, and Repulsion.
  - *Cause 1:* GU assigns a `300.0`-frame (`5 s`) timeout (`proxy+0x1a8` / `+0x1ac`) to world-positioned
    unattached effect proxies (`post_at()`). When the timer expired, GU called `uEff[+0x128]`
    (stop-emission only, not kill) and destroyed the proxy while its child `uEff` (`ms_fc5_00e`, lifetime
    `37,856-50,880` frames) stayed alive permanently in mid-air, and `fx_follow()` immediately re-posted a
    new marker.
  - *Cause 2:* Stopping a newly-spawned marker during rapid movement while its child `uEff` was still in
    `unit_state == 0` was ignored by GU's `uEff[+0x40]` stop handler (`(unit_state - 1) <= 1`), leaving
    the old `uEff` alive while its proxy lingered in `state = 2`.
  - *Fix:* `ms_act.c` now refreshes `proxy+0x1ac = 0.0f` during active `fx_follow()` tracking, queues
    pending `MS_EFX_STOP(h, 1)` calls (`s_fx_kill[]` / `fx_kill_tick()`) whenever a child `uEff` is still
    in `unit_state == 0` until it initializes and can be killed cleanly, and gates `moved: re-posted` on
    `age >= 2.0f` ticks while continuing smooth position tracking via `MS_EFX_SET_POS`.
- **Missing Magnet Spike weapon icon in non-English languages and with HD UI mods (Issue #4).**
  Earlier releases shipped a modified `romfs/nativeNX/eng/arc/resident_eng.arc`, which left the weapon icon
  blank in Spanish (`spa`), French (`fre`), German (`ger`), Italian (`ita`), and Chinese (`chS`/`chT`), and
  conflicted with HD UI texture packs.
  - *Fix:* Added a runtime texture hook `ms_local_icon_tex` (`porting/module/icon_tex.c`, hooked at
    `0xb518a0` in `rTexture::load`) that paints the two Magnet Spike weapon icon cells directly into
    `HD_cmn_icon_GSM_NOMIP` in Tegra X1 block-linear RGBA8 layout right before GPU upload. Supports **all 7
    game languages** (`chS`, `chT`, `eng`, `fre`, `ger`, `ita`, `spa`) and **HD UI texture scales**
    (`1x..8x`), automatically skipping any cell that already has non-empty alpha (`> 8`) so custom HD UI
    Magnet Spike icons are preserved. Removed `resident_eng.arc` from the mod payload (~1.8 MB smaller).
- **Marker Shot Gun model staying permanently above the weapon after firing (Issue #5).**
  After shooting the Magnet Marker and returning to neutral, the cylindrical marker-shot hand piece
  (`effect\pl\w05\ms_gun`, PEL `3415`) stayed hovering above the weapon indefinitely.
  - *Cause:* `msgun.py` (`build_efl`) copied its `EM17` emitter block from `MODEL_TEMPLATE`
    (`cm123_041[0]`), whose `+0x0c` field was `0x00000001` (GU's infinite emitter loop bit 28 in
    `Gen[+0x28]`), making `ms_gun` the only EFL in `w05.arc` with the infinite-loop flag set.
  - *Fix:* `msgun.py` now copies `EM17` from `mhffx2gu.TEMPLATE` (`+0x0c = 0x00000000`, one-shot). In
    `romfs/nativeNX/arc/player/quest/w05.arc`, only byte `604` of `effect\pl\w05\ms_gun` changed
    (`0x01 -> 0x00`); all `383` other entries in `w05.arc` (including all 40 Beta 3 upscaled Frontier
    weapon sound waves) are byte-for-byte identical to beta.3.

See [ISSUES_4_5_FIX.md](ISSUES_4_5_FIX.md) for binary root causes, addresses, and test evidence.

## Not changed

- **All 40 Beta 3 upscaled Frontier weapon sound waves are 100% bit-for-bit preserved** across `001.arc`,
  `mat_b.arc`, `mat_i.arc`, and `w05.arc`.
- All 52 other RomFS files (40 weapon models, `g00.arc`, motion banks `w05_m*.arc`, sound banks
  `001.arc`/`mat_b.arc`/`mat_i.arc`, and `ms_hud00.tex`) are byte-for-byte identical to beta.3.
- Weapon IDs, recipes, stats, damage, sharpness, animations, names, Glaive-style aim, controls, and
  Beta 2's effect-area fix are unchanged.

## Install or update

1. Close MHGURecomp and back up your save folder.
2. Download **Magnet-Spike-v0.1.0-beta.4.zip**.
3. Move the previous Magnet-Spike folder outside `mods`, then put the new **Magnet-Spike** folder in `mods`.
   Keep only one copy enabled and restart.

Existing weapons need no recrafting or save editing. See [INSTALL.md](INSTALL.md) inside the ZIP.

## Validation and known issues

- **Compiled ARM32 regression suite (34/41 passed, 0 regressions vs beta.3's 31/38):**
  - `porting/test_marker_carrier.py` (`9/9` passed): verifies `proxy+0x1ac` timeout reset, deferred kill
    across `unit_state == 0 -> 1/2`, and 2-tick `moved: re-posted` gate on real compiled ARM32 code.
  - `porting/test_icon_tex.py` (`34/34` passed): verifies compiled `ms_local_icon_tex_c` pixel-for-pixel
    on all 7 real vanilla language atlases (`chS`, `chT`, `eng`, `fre`, `ger`, `ita`, `spa`), `4x`
    (`1024x2048`) HD UI scaling, custom HD icon preservation, and non-icon/BC3 texture rejection.
  - `porting/test_gun_efl.py` (`6/6` passed): verifies `ms_gun` `EM17[+0x0c] == 0` in `w05.arc`, `msgun.py`
    generator output, and single-byte delta vs beta.3.
  - `porting/test_effect_area.py` (`58/58` passed) plus all earlier compiled regressions matched beta.3.
- **3x clean-room deterministic build:** three fresh isolated workspaces (`final-beta4-a`, `final-beta4-b`,
  `final-beta4-c`) built byte-identical `exefs/subsdk1`, `.ips` patch, and all 55 payload files.
- **Live native MHGURecomp tests (muted, disposable save copies, source saves verified unchanged):**
  - *Official MHGURecomp 0.18.0 (`MHGU_LANG=es` Spanish boot + extracted release ZIP sanity launch):*
    `ms-icon` painted both `spa\GUI\99_texture\HD_cmn_icon_GSM_NOMIP` (`2/2 cells`) and
    `eng\GUI\99_texture\HD_cmn_icon_GSM_NOMIP` (`2/2 cells`), `CommonMsg 90` patched in both languages,
    `PEL 3415` (`ms_gun`) spawned on shot and cleanly despawned in neutral (`alive: false`), zero fatals.
  - *Held-monster combat & Attraction/Repulsion verification (`quest 404`, Volvidon fixture):* marker proxy
    survived >10 s past GU's 5 s timeout with zero `ended by itself` reposts, Attraction (`act 58`) and
    Repulsion (`act 66`) ran cleanly, old marker `uEff`s were freed (`alive: false`), and screenshots
    confirmed a single clean orb on the monster and zero hovering gun.
  - *Beta 2 area-change regression (`camp -> Area 1`):* camp shot gun despawned cleanly, marker hit in
    Area 1 on first shot with `area_0x1a4 == [1]` and `visible_0x18c == [1]`.

Not checked in this build: connected multiplayer, split screen, a full player hunt from start to finish,
in-game eating/drinking, third-party HD UI packs live in-game (verified via synthetic `4x` `1024x2048`
Unicorn harness), and MHGURecomp versions other than 0.18.0. This remains an experimental beta. See
[ISSUES_4_5_FIX.md](ISSUES_4_5_FIX.md) and `release-validation.json` for the exact tested scope.

## Downloads

Use **Magnet-Spike-v0.1.0-beta.4.zip** to play. The separately attached **Magnet-Spike-v0.1.0-beta.4-source.zip**
contains the matching source (including the new fixes, runtime icon painter, and compiled ARM regression
harnesses; no game audio, textures, or assets). The other three attachments are `release-manifest.json`,
`release-validation.json` and `SHA256SUMS.txt`. No diagnostic build is part of this release.

Code is GPL-3.0-or-later; see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
Original game content belongs to Capcom and is not covered by the code license.
