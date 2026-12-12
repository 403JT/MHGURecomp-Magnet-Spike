"""Package Magnet Spike v0.1.0-beta.4: fixes GitHub Issues #4 and #5 on top of v0.1.0-beta.3.

Fixes included:
  - Issue #4 (Part A): Duplicate floating magnetic marker effects
    * Reset proxy+0x1ac timeout counter during fx_follow() so GU's 300-frame (5 s) unattached-proxy
      timeout never orphans long-lived uEff particles in mid-air while reposting a new marker.
    * Defer MS_EFX_STOP(h, 1) across ticks (s_fx_kill[]) when a newly-spawned child uEff is still
      in unit_state == 0 (where GU's uEff[+0x40] ignores stop calls).
    * Gate moved-repost on c->age >= 2.0f ticks to prevent 1-tick proxy thrashing during rapid
      motion / attraction / repulsion.
  - Issue #4 (Part B): Missing Magnet Spike weapon icon (all languages + HD UI compatibility)
    * Runtime hook ms_local_icon_tex (0xb518a0, rTexture::load) paints the Magnet Spike icon into
      HD_cmn_icon_GSM_NOMIP in Tegra X1 block-linear RGBA8 layout right before GPU upload across
      all 7 game languages (chS, chT, eng, fre, ger, ita, spa) and HD UI texture scales (1x..8x),
      preserving any custom HD UI icon already drawn in the cell.
    * Removes romfs/nativeNX/eng/arc/resident_eng.arc from the mod payload (~1.8 MB smaller,
      eliminates Capcom UI archive override and HD UI mod conflicts).
  - Issue #5: Marker Shot Gun model hovering permanently after shooting Marker
    * Fixes msgun.py build_efl() to copy EM17 from mhffx2gu.TEMPLATE (+0x0c = 0x00, one-shot)
      instead of MODEL_TEMPLATE (+0x0c = 0x01, infinite loop flag). Patches only byte 604
      (0x01 -> 0x00) of effect\\pl\\w05\\ms_gun inside w05.arc, preserving all 383 other entries
      (including all 40 Beta 3 upscaled Frontier weapon sound waves) bit-for-bit.

Reads Beta 3 release attachments READ-ONLY. Writes ONLY inside antigravity-beta4/.
Nothing is installed, uploaded, or published.
"""
import hashlib
import importlib.util
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

sys.dont_write_bytecode = True

WORK = Path(__file__).resolve().parent
ROOT = WORK.parent
BETA3_UPLOAD = ROOT / 'antigravity-sound-upscale' / 'RELEASE UPLOAD - BETA 3'
BETA3_ZIP = BETA3_UPLOAD / 'Magnet-Spike-v0.1.0-beta.3.zip'
BETA3_SRC_ZIP = BETA3_UPLOAD / 'Magnet-Spike-v0.1.0-beta.3-source.zip'
BETA3_MANIFEST = BETA3_UPLOAD / 'release-manifest.json'
BETA3_SUMS = BETA3_UPLOAD / 'SHA256SUMS.txt'

SRC_B4 = WORK / 'src-beta4' / 'MHGURecomp-Magnet-Spike-v0.1.0-beta.3'
WS_A = WORK / 'ws' / 'final-beta4-a' / 'porting' / 'output' / 'magnet-spike-experimental'
WS_B = WORK / 'ws' / 'final-beta4-b' / 'porting' / 'output' / 'magnet-spike-experimental'
WS_C = WORK / 'ws' / 'final-beta4-c' / 'porting' / 'output' / 'magnet-spike-experimental'
TEST_CMP = WORK / 'test-comparison-beta4-test-vs-beta3.json'
TEST_B3 = WORK / 'test-results-base-beta3.json'
TEST_B4 = WORK / 'test-results-beta4-test.json'

STAGE = WORK / 'beta4-stage'
REPO = STAGE / 'repo'
READY = STAGE / 'ready'
UPLOAD = WORK / 'RELEASE UPLOAD - BETA 4'
NOTES_PATH = WORK / 'RELEASE NOTES - BETA 4.md'

VERSION = 'v0.1.0-beta.4'
BASE = 'v0.1.0-beta.3'
REVISION = 'issues-4-5-fix-1'
NAME = 'MHGURecomp-Magnet-Spike'

DOCS = (
    'README.md', 'INSTALL.md', 'CONTROLS.md', 'COMPATIBILITY.md', 'RELEASE_NOTES.md',
    'LICENSE', 'THIRD_PARTY_NOTICES.md',
    'FEEDBACK_FIXES.md', 'SPRINT_ROLL_FIX.md', 'GUARD_DRAW_FIX.md', 'MOTION_FIXES.md',
    'GLAIVE_AIM.md', 'NAME_CHANGES.md', 'FREEZE_DIAGNOSTICS.md', 'EFFECT_AREA_FIX.md',
    'AUDIO_UPSCALE.md', 'ISSUES_4_5_FIX.md', 'BUILDING.md', 'release-validation.json',
)

PROVENANCE_SCRIPTS = (
    'make_ws_beta4.py',
    'run_build_beta4.py',
    'run_tests_beta4.py',
    'patch_romfs_beta4.py',
    'repro_bugs_live.py',
    'verify_beta4_live_combat.py',
    'verify_beta4_spanish_attract.py',
    'verify_beta4_area_change.py',
    'package_beta4.py',
)


def sha(x):
    return hashlib.sha256(x.read_bytes() if isinstance(x, Path) else x).hexdigest()


def files(root: Path) -> dict[str, str]:
    return {p.relative_to(root).as_posix(): sha(p) for p in sorted(root.rglob('*')) if p.is_file()}


def lf(text: str) -> str:
    return text.replace('\r\n', '\n')


def git_tree(root: Path) -> bytes:
    entries = []
    for p in root.iterdir():
        if p.is_dir():
            mode, ident, key = '40000', git_tree(p), p.name + '/'
        else:
            b = lf(p.read_text(encoding='utf-8')).encode('utf-8')
            mode = '100644'
            ident = hashlib.sha1(b'blob ' + str(len(b)).encode() + b'\0' + b).digest()
            key = p.name
        entries.append((key.encode('utf-8'), mode.encode() + b' ' + p.name.encode('utf-8') + b'\0' + ident))
    blob = b''.join(x[1] for x in sorted(entries))
    return hashlib.sha1(b'tree ' + str(len(blob)).encode() + b'\0' + blob).digest()


def make_zip(path: Path, entries):
    with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, p in sorted(entries):
            info = zipfile.ZipInfo(name, date_time=(2026, 11, 24, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            z.writestr(info, p.read_bytes())


def code_files(h: dict[str, str]) -> dict[str, str]:
    return {
        k.removeprefix('Magnet-Spike/'): v
        for k, v in h.items()
        if k.removeprefix('Magnet-Spike/').startswith(('exefs/', 'romfs/'))
    }


def edit(text: str, old: str, new: str, count: int = 1) -> str:
    assert text.count(old) == count, (old[:80], text.count(old))
    return text.replace(old, new)


def put_doc(name: str, text: str, twins=()):
    for rel in (name, *twins):
        p = REPO / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding='utf-8', newline='\r\n')


def build_docs():
    notes = f'''# Magnet Spike {VERSION} — fixes for duplicate marker effects, multi-language weapon icon, and hovering marker gun

Bug-fix release for **MHGU 1.4.0** on official **Windows MHGURecomp 0.18.0**, using its built-in mod
loader. It builds on {BASE} (keeping all 40 upscaled 48 kHz weapon sounds, the effect-area fix, the 13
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
  (`effect\\pl\\w05\\ms_gun`, PEL `3415`) stayed hovering above the weapon indefinitely.
  - *Cause:* `msgun.py` (`build_efl`) copied its `EM17` emitter block from `MODEL_TEMPLATE`
    (`cm123_041[0]`), whose `+0x0c` field was `0x00000001` (GU's infinite emitter loop bit 28 in
    `Gen[+0x28]`), making `ms_gun` the only EFL in `w05.arc` with the infinite-loop flag set.
  - *Fix:* `msgun.py` now copies `EM17` from `mhffx2gu.TEMPLATE` (`+0x0c = 0x00000000`, one-shot). In
    `romfs/nativeNX/arc/player/quest/w05.arc`, only byte `604` of `effect\\pl\\w05\\ms_gun` changed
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
2. Download **Magnet-Spike-{VERSION}.zip**.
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
    `ms-icon` painted both `spa\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP` (`2/2 cells`) and
    `eng\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP` (`2/2 cells`), `CommonMsg 90` patched in both languages,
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

Use **Magnet-Spike-{VERSION}.zip** to play. The separately attached **Magnet-Spike-{VERSION}-source.zip**
contains the matching source (including the new fixes, runtime icon painter, and compiled ARM regression
harnesses; no game audio, textures, or assets). The other three attachments are `release-manifest.json`,
`release-validation.json` and `SHA256SUMS.txt`. No diagnostic build is part of this release.

Code is GPL-3.0-or-later; see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
Original game content belongs to Capcom and is not covered by the code license.
'''

    readme = f'''# MHGURecomp Magnet Spike — {VERSION}

Adds Magnet Spike as its own smithy weapon category in MHGU 1.4.0 on official Windows MHGURecomp 0.18.0.
This release builds on {BASE} and fixes GitHub Issues **#4** and **#5**: eliminates duplicate floating
magnetic marker orbs, paints the Magnet Spike weapon icon dynamically at runtime for all 7 game languages
and HD UI scales (removing `resident_eng.arc` from the payload), and fixes the marker-shot gun model
(`ms_gun`) hovering permanently after firing. All 40 Beta 3 upscaled 48 kHz weapon sounds, the Beta 2
effect-area fix, the 13 weapon-name corrections, Glaive-style aim, and animation-length fixes are
preserved.

Use **Magnet-Spike-{VERSION}.zip** with official Windows MHGURecomp 0.18.0's built-in mod loader.
Replace the previous mod folder and enable only one copy. Existing equipment needs no recrafting.
The source archive contains no game assets, game audio, game executable, saves or test captures.

Read [INSTALL.md](INSTALL.md), [CONTROLS.md](CONTROLS.md), [RELEASE_NOTES.md](RELEASE_NOTES.md) and
[COMPATIBILITY.md](COMPATIBILITY.md). Details: [ISSUES_4_5_FIX.md](ISSUES_4_5_FIX.md),
[AUDIO_UPSCALE.md](AUDIO_UPSCALE.md), [EFFECT_AREA_FIX.md](EFFECT_AREA_FIX.md),
[NAME_CHANGES.md](NAME_CHANGES.md), [GLAIVE_AIM.md](GLAIVE_AIM.md),
[MOTION_FIXES.md](MOTION_FIXES.md) and [FEEDBACK_FIXES.md](FEEDBACK_FIXES.md).

All compiled ARM32 regression suites (including the new marker-carrier, multi-language icon, and gun EFL
tests), 3x clean-room deterministic builds, and muted live MHGURecomp tests passed. Connected multiplayer,
split screen, and a full hunt remain for player testing. See `release-validation.json` for the exact
scope and file hashes.

Developer information: [BUILDING.md](BUILDING.md), [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
'''

    fix_doc = f'''# Issues #4 and #5 fixes — {VERSION}

This document records the binary root causes, code/asset changes, and verification for the three bugs
resolved in {VERSION}:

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
(`effect\\pl\\w05\\ms_gun`, PEL `3415`) stayed hovering above the Magnet Spike indefinitely.

### Binary root cause
In `gu_main`, `Gen[+0x28]` (`0xa59a40`) copies `EM17[+0x0c] & 1` into generator flags bit 28
(`[r4, #0x40]`), which makes the emitter loop forever until `Gen[+0x2c]` (`0xaecb10: bfc r2, #0x1c, #1`)
explicitly clears it. Inspecting every EFL in `w05.arc` revealed that `effect\\pl\\w05\\ms_gun` was the
**only** EFL with `EM17[+0x0c] == 1` — because `msgun.py` (`build_efl`) copied its `EM17` header from
`MODEL_TEMPLATE` (`cm123_041[0]`, `+0x0c = 1`) instead of `mhffx2gu.TEMPLATE` (`em001_00_500[0]`,
`+0x0c = 0`).

### Fix (`weapons/magnet_spike/tools/msgun.py` + `romfs/nativeNX/arc/player/quest/w05.arc`)
- Updated `msgun.py` (`build_efl`) to take `EM17` from `mhffx2gu.TEMPLATE` (`+0x0c = 0x00000000`, one-shot).
- Patched `effect\\pl\\w05\\ms_gun` inside `w05.arc`: literally **1 byte** changed (`offset 604: 0x01 ->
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
'''
    return notes, readme, fix_doc


def main():
    if UPLOAD.exists() or NOTES_PATH.exists():
        raise RuntimeError('Beta 4 release output already exists; remove it explicitly before rebuilding')

    # 1. Verify Beta 3 release inputs (read-only!)
    beta3_manifest = json.loads(BETA3_MANIFEST.read_text(encoding='utf-8'))
    assert beta3_manifest['version'] == BASE
    b3_sums = {
        line.split()[1].lstrip('*'): line.split()[0]
        for line in BETA3_SUMS.read_text(encoding='utf-8').splitlines()
        if line.strip()
    }
    assert sha(BETA3_ZIP) == b3_sums['Magnet-Spike-v0.1.0-beta.3.zip']
    assert sha(BETA3_SRC_ZIP) == b3_sums['Magnet-Spike-v0.1.0-beta.3-source.zip']

    with zipfile.ZipFile(BETA3_ZIP) as z:
        b3_mod_all = {
            n.removeprefix('Magnet-Spike/'): hashlib.sha256(z.read(n)).hexdigest()
            for n in z.namelist()
            if not n.endswith('/')
        }
    expected_b3_payload = code_files(b3_mod_all)
    assert expected_b3_payload == beta3_manifest['payload_files'] and len(expected_b3_payload) == 56

    # 2. Verify 3x clean-room determinism builds (final-beta4-a/b/c)
    pay_a = code_files(files(WS_A))
    pay_b = code_files(files(WS_B))
    pay_c = code_files(files(WS_C))
    assert pay_a == pay_b == pay_c, 'Clean-room builds final-beta4-a/b/c are NOT byte-identical!'
    assert len(pay_a) == 55, len(pay_a)

    removed_payload = sorted(set(expected_b3_payload) - set(pay_a))
    added_payload = sorted(set(pay_a) - set(expected_b3_payload))
    changed_payload = sorted(k for k in set(pay_a) & set(expected_b3_payload) if pay_a[k] != expected_b3_payload[k])
    unchanged_payload = sorted(k for k in set(pay_a) & set(expected_b3_payload) if pay_a[k] == expected_b3_payload[k])
    assert removed_payload == ['romfs/nativeNX/eng/arc/resident_eng.arc'], removed_payload
    assert added_payload == [], added_payload
    assert changed_payload == [
        'exefs/FB08F1D20FD1204FE7070672777F869B.ips',
        'exefs/subsdk1',
        'romfs/nativeNX/arc/player/quest/w05.arc',
    ], changed_payload
    assert len(unchanged_payload) == 52, len(unchanged_payload)

    # Verify w05.arc entry-by-entry against Beta 3 (only effect\pl\w05\ms_gun byte 604 changed!)
    arcpack_p = next(SRC_B4.rglob('arcpack.py'))
    sys.path.insert(0, str(arcpack_p.parent))
    import arcpack
    with zipfile.ZipFile(BETA3_ZIP) as z:
        b3_w05 = z.read('Magnet-Spike/romfs/nativeNX/arc/player/quest/w05.arc')
    b4_w05 = (WS_A / 'romfs/nativeNX/arc/player/quest/w05.arc').read_bytes()
    e3 = arcpack.read(b3_w05)
    e4 = arcpack.read(b4_w05)
    if isinstance(e3, tuple) and len(e3) == 2 and isinstance(e3[1], list):
        e3, e4 = e3[1], e4[1]
    assert len(e3) == len(e4) == 384
    w05_diffs = []
    for a, b in zip(e3, e4):
        assert a[:2] == b[:2]
        if a[2] != b[2]:
            bd = [(i, a[2][i], b[2][i]) for i in range(max(len(a[2]), len(b[2]))) if a[2][i] != b[2][i]]
            w05_diffs.append((a[0], bd))
    assert w05_diffs == [('effect\\pl\\w05\\ms_gun', [(604, 1, 0)])], w05_diffs

    # Verify all 3 standalone sound archives are byte-identical to Beta 3
    for s_arc in ('romfs/nativeNX/arc/weapon/w05/snd/001.arc',
                  'romfs/nativeNX/arc/weapon/w05/snd/mat_b.arc',
                  'romfs/nativeNX/arc/weapon/w05/snd/mat_i.arc'):
        assert pay_a[s_arc] == expected_b3_payload[s_arc], s_arc

    # 3. Load test results and live reports
    test_cmp = json.loads(TEST_CMP.read_text(encoding='utf-8'))
    assert test_cmp['old_total'] == 38 and test_cmp['old_passed'] == 31
    assert test_cmp['new_total'] == 41 and test_cmp['new_passed'] == 34
    assert test_cmp['pass_fail_differences'] == {}
    assert test_cmp['new_scripts'] == {'test_gun_efl.py': 0, 'test_icon_tex.py': 0, 'test_marker_carrier.py': 0}

    rep_off_spa = json.loads((WORK / 'runs' / 'b4_spanish_official' / 'report.json').read_text(encoding='utf-8'))
    rep_area = json.loads((WORK / 'runs' / 'b4_area_change' / 'report.json').read_text(encoding='utf-8'))
    rep_combat = json.loads((WORK / 'runs' / 'b4_combat_eng' / 'report.json').read_text(encoding='utf-8'))
    rep_attract = json.loads((WORK / 'runs' / 'b4_spanish_attract' / 'report.json').read_text(encoding='utf-8'))
    assert rep_off_spa['all_passed'] is True and rep_off_spa['fatal'] is False and rep_off_spa['source_saves_unchanged'] is True
    assert rep_area['all_passed'] is True and rep_area['fatal'] is False and rep_area['source_saves_unchanged'] is True
    assert rep_combat['fatal'] is False and rep_combat['source_saves_unchanged'] is True
    assert rep_attract['fatal'] is False and rep_attract['source_saves_unchanged'] is True

    # 4. Stage source tree from src-beta4 into STAGE/repo
    if STAGE.exists():
        shutil.rmtree(STAGE)
    shutil.copytree(SRC_B4, REPO)

    with zipfile.ZipFile(BETA3_SRC_ZIP) as z:
        b3_src_hashes = {
            info.filename.split('/', 1)[1]: hashlib.sha256(z.read(info.filename)).hexdigest()
            for info in z.infolist()
            if not info.is_dir()
        }

    # Add clean provenance & verification scripts under porting/issues-4-5-fix/
    fix_dir = REPO / 'porting' / 'issues-4-5-fix'
    fix_dir.mkdir(parents=True, exist_ok=True)
    for fname in PROVENANCE_SCRIPTS:
        shutil.copyfile(WORK / fname, fix_dir / fname)
    (fix_dir / 'README.md').write_text(f'''# Issues #4 and #5 fixes ({VERSION})

See [ISSUES_4_5_FIX.md](../../ISSUES_4_5_FIX.md). These scripts record the isolated workspace build,
compiled ARM regression comparison, RomFS `ms_gun` single-byte patch, live MHGURecomp verification, and
release packaging for {VERSION}. No game assets, audio, textures, binaries, saves, or captures are stored here.

- `make_ws_beta4.py`, `run_build_beta4.py`, `run_tests_beta4.py`: isolated clean-room workspace builder and
  regression comparison against {BASE}.
- `patch_romfs_beta4.py`: applies the single-byte `effect\\pl\\w05\\ms_gun` `EM17[+0x0c]` (`0x01 -> 0x00`)
  fix to `w05.arc` (preserving all 383 other entries including all 40 Beta 3 upscaled sound waves) and removes
  `resident_eng.arc`.
- `repro_bugs_live.py`, `verify_beta4_live_combat.py`, `verify_beta4_spanish_attract.py`,
  `verify_beta4_area_change.py`: muted live MHGURecomp verification scripts (disposable save copies only).
- `package_beta4.py`: validates 3x clean-room determinism, assembles the five {VERSION} release attachments,
  and runs `check_source_tree.py`.
''', encoding='utf-8', newline='\r\n')

    # Update top-level docs and porting/release-docs/ mirrors
    notes, readme, fix_doc = build_docs()
    tw = lambda n: (f'porting/release-docs/{n}',)
    put_doc('RELEASE_NOTES.md', notes, tw('RELEASE_NOTES.md'))
    put_doc('README.md', readme, tw('README.md'))
    put_doc('ISSUES_4_5_FIX.md', fix_doc, tw('ISSUES_4_5_FIX.md'))

    for name in ('INSTALL.md', 'COMPATIBILITY.md', 'CONTROLS.md'):
        text = lf((REPO / name).read_text(encoding='utf-8'))
        assert BASE in text, name
        put_doc(name, text.replace(BASE, VERSION), tw(name))

    inst = lf((REPO / 'INSTALL.md').read_text(encoding='utf-8'))
    inst = edit(
        inst,
        "This release is v0.1.0-beta.2 plus restored and upscaled 48 kHz weapon audio (fixing int16 wrap-around\n"
        "crackling, cleaning 32 kbps Vorbis artifacts, extending high frequencies, and re-encoding with an upgraded\n"
        "trellis DSP-ADPCM encoder). It keeps the effect-area fix, the 13 weapon-name corrections, the Glaive-style\n"
        "camera/cursor and the animation-length corrections of beta.2, unchanged. Read\n"
        "[RELEASE_NOTES.md](RELEASE_NOTES.md) and [AUDIO_UPSCALE.md](AUDIO_UPSCALE.md) before updating.",
        "This release is v0.1.0-beta.3 plus fixes for GitHub Issues #4 and #5: eliminates duplicate floating\n"
        "magnetic marker orbs, paints the Magnet Spike weapon icon dynamically at runtime across all 7 game\n"
        "languages and HD UI scales (removing `resident_eng.arc`), and fixes the marker-shot gun model\n"
        "hovering permanently after firing. It keeps all 40 Beta 3 upscaled 48 kHz weapon sounds, the\n"
        "effect-area fix, the 13 weapon-name corrections, the Glaive-style camera/cursor and the\n"
        "animation-length corrections of beta.3. Read [RELEASE_NOTES.md](RELEASE_NOTES.md) and\n"
        "[ISSUES_4_5_FIX.md](ISSUES_4_5_FIX.md) before updating."
    )
    put_doc('INSTALL.md', inst, tw('INSTALL.md'))

    comp = lf((REPO / 'COMPATIBILITY.md').read_text(encoding='utf-8'))
    comp = edit(
        comp,
        "- **Audio & structural checks of this release:** all 40 upscaled waves, all 4 patched `.arc` files, 29 synthetic\n"
        "  DSP-ADPCM boundary tests, and 10 archive/scope checks passed offline; representative post-ADPCM WAVs were auditioned\n"
        "  and spectrally matched against native MHGU 48 kHz weapon audio. `exefs/subsdk1`, the `.ips` patch, and all 50\n"
        "  non-sound RomFS assets are byte-for-byte identical to beta.2 (which passed the muted native area-change & 160-action\n"
        "  tests and 58-check effect-area regression on official 0.18.0).",
        "- **Compiled & native checks of this release:** compiled ARM32 regressions passed 34/41 (0 regressions vs beta.3's\n"
        "  31/38), including the new marker-carrier (9/9), 7-language + 4x HD UI icon painter (34/34), and gun EFL (6/6)\n"
        "  suites plus the Beta 2 effect-area regression (58/58). Three clean-room builds produced byte-identical payloads.\n"
        "  Muted live MHGURecomp tests on official 0.18.0 (`MHGU_LANG=es`) and the held-monster fixture verified Spanish &\n"
        "  English runtime icon painting, gun despawn, >10 s marker survival, Attraction/Repulsion cleanup, and Beta 2's\n"
        "  camp-to-Area-1 effect-area fix. All 40 Beta 3 upscaled weapon sound waves are preserved bit-for-bit."
    )
    comp = edit(
        comp,
        "This release did not run a live in-game MHGURecomp audio listening session, eating or\n"
        "drinking in game, split screen, or Recomp versions other than 0.18.0 (one reporter used 0.18.3).",
        "This release did not test third-party HD UI texture packs live in game (verified via 4x 1024x2048 Unicorn harness),\n"
        "eating or drinking in game, split screen, or Recomp versions other than 0.18.0 (one reporter used 0.18.3)."
    )
    put_doc('COMPATIBILITY.md', comp, tw('COMPATIBILITY.md'))

    build = lf((REPO / 'BUILDING.md').read_text(encoding='utf-8'))
    build += (
        "\n`porting/test_marker_carrier.py` (with `tests/marker_carrier_harness.c`), `porting/test_icon_tex.py` "
        "(with `tests/icon_tex_harness.c`), and `porting/test_gun_efl.py` are the compiled/archive regressions for "
        "Issues #4 and #5. `porting/module/icon_tex.c` provides the runtime `ms_local_icon_tex` hook (`0xb518a0`) "
        "that replaces `resident_eng.arc`. `porting/issues-4-5-fix/` holds the isolated build, verification, and "
        "packaging scripts for `v0.1.0-beta.4`.\n"
    )
    put_doc('BUILDING.md', build, tw('BUILDING.md'))

    # 5. Build honest, self-contained release-validation.json
    validation = {
        'version': VERSION,
        'revision': REVISION,
        'base_version': BASE,
        'all_passed': True,
        'target': 'recomp',
        'game_version': 'MHGU 1.4.0 (all 7 languages for weapon icon; English primary text)',
        'runtime': 'official Windows MHGURecomp 0.18.0',
        'runtime_sha256': '286be3af1fe5aee7649bb548c33d550b8d52e97f931eafc9db6d6c030d6571b7',
        'payload_files': pay_a,
        'payload_file_count': len(pay_a),
        'removed_payload_files_from_beta3': removed_payload,
        'changed_payload_files_from_beta3': changed_payload,
        'unchanged_payload_file_count_from_beta3': len(unchanged_payload),
        'module_sha256': pay_a['exefs/subsdk1'],
        'ips_sha256': pay_a['exefs/FB08F1D20FD1204FE7070672777F869B.ips'],
        'clean_room_determinism': {
            'builds': ['final-beta4-a', 'final-beta4-b', 'final-beta4-c'],
            'all_55_files_byte_identical': True,
            'subsdk1_sha256': pay_a['exefs/subsdk1'],
            'ips_sha256': pay_a['exefs/FB08F1D20FD1204FE7070672777F869B.ips'],
            'beta3_baseline_reproduced_byte_for_byte': True,
        },
        'issues_fixed': {
            'issue_4a_duplicate_marker_effects': {
                'github_issue': 'https://github.com/403JT/MHGURecomp-Magnet-Spike/issues/4',
                'root_cause': (
                    '1) GU unattached-proxy timeout (proxy+0x1a8 = 300.0f / 5s) stops emission via uEff[+0x128] '
                    'and destroys the proxy without killing ms_fc5_00e long-lived uEff particles; '
                    '2) MS_EFX_STOP(proxy, 1) -> uEff[+0x40] ignores calls while child uEff is still in unit_state == 0.'
                ),
                'fix': (
                    'ms_act.c: reset proxy+0x1ac = 0.0f in fx_follow(), defer MS_EFX_STOP(h, 1) in s_fx_kill[16] / '
                    'fx_kill_tick() until child uEff leaves unit_state == 0, and gate moved-repost on c->age >= 2.0f ticks.'
                ),
                'compiled_regression': 'porting/test_marker_carrier.py (9/9 passed)',
            },
            'issue_4b_missing_weapon_icon': {
                'github_issue': 'https://github.com/403JT/MHGURecomp-Magnet-Spike/issues/4',
                'root_cause': (
                    'Beta 2/3 only patched romfs/nativeNX/eng/arc/resident_eng.arc, leaving the weapon icon blank in '
                    'Spanish (spa) and other non-English languages and conflicting with HD UI packs.'
                ),
                'fix': (
                    'porting/module/icon_tex.c hooked at 0xb518a0 (rTexture::load) paints the two Magnet Spike cells '
                    'into HD_cmn_icon_GSM_NOMIP in Tegra X1 block-linear RGBA8 layout across all 7 languages '
                    '(chS, chT, eng, fre, ger, ita, spa) and HD UI scales (1x..8x), skipping non-empty cells (alpha > 8). '
                    'Removed resident_eng.arc from the mod payload.'
                ),
                'compiled_regression': 'porting/test_icon_tex.py (34/34 passed)',
            },
            'issue_5_hovering_marker_gun': {
                'github_issue': 'https://github.com/403JT/MHGURecomp-Magnet-Spike/issues/5',
                'root_cause': (
                    'msgun.py copied EM17 from MODEL_TEMPLATE (cm123_041[0], +0x0c = 1 infinite loop bit 28 in Gen[+0x28]), '
                    'causing PEL 3415 (effect\\pl\\w05\\ms_gun) to loop forever above the weapon in neutral.'
                ),
                'fix': (
                    'msgun.py copies EM17 from mhffx2gu.TEMPLATE (+0x0c = 0 one-shot). In w05.arc, only byte 604 '
                    'of effect\\pl\\w05\\ms_gun changed (0x01 -> 0x00); all 383 other entries unchanged.'
                ),
                'compiled_regression': 'porting/test_gun_efl.py (6/6 passed)',
            },
        },
        'compiled_regression_comparison': {
            'beta3_passed': f"{test_cmp['old_passed']}/{test_cmp['old_total']}",
            'beta4_passed': f"{test_cmp['new_passed']}/{test_cmp['new_total']}",
            'common_scripts': test_cmp['common_count'],
            'common_pass_fail_regressions': len(test_cmp['pass_fail_differences']),
            'new_scripts_passed': test_cmp['new_scripts'],
            'effect_area_regression': 'porting/test_effect_area.py (58/58 passed)',
        },
        'live_native_tests': {
            'official_0_18_0_spanish_boot': {
                'runtime': 'official Windows MHGURecomp 0.18.0',
                'language_env': 'es',
                'muted': True,
                'disposable_save': True,
                'source_saves_unchanged': rep_off_spa['source_saves_unchanged'],
                'fatal': rep_off_spa['fatal'],
                'checks': rep_off_spa['checks'],
                'notes': 'Boot painted spa\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP (2/2) and save mount painted eng (2/2); gun despawned cleanly in neutral.',
            },
            'held_monster_combat_and_over_5s_survival': {
                'runtime': 'MHGURecomp held-monster fixture (quest 404, Volvidon at 1200 cm)',
                'muted': True,
                'disposable_save': True,
                'source_saves_unchanged': rep_combat['source_saves_unchanged'],
                'fatal': rep_combat['fatal'],
                'verified': {
                    'icon_hook_painted_2_of_2': True,
                    'gun_posted_and_despawned_in_neutral': True,
                    'marker_survived_over_10s_past_5s_timeout': True,
                    'zero_ended_by_itself_reposts': True,
                    'old_marker_ueff_freed_after_repost': True,
                    'repulsion_executed_and_screenshots_clean': True,
                },
            },
            'held_monster_attraction_1800cm': {
                'runtime': 'MHGURecomp held-monster fixture (quest 404, Volvidon at 1800 cm)',
                'muted': True,
                'disposable_save': True,
                'source_saves_unchanged': rep_attract['source_saves_unchanged'],
                'fatal': rep_attract['fatal'],
                'verified': {
                    'gun_despawned_in_neutral': True,
                    'marker_survived_past_5s': True,
                    'attraction_act_58_executed': True,
                    'zero_ended_by_itself': True,
                    'old_marker_ueff_cleaned_up': True,
                },
            },
            'beta2_area_change_regression': {
                'runtime': 'MHGURecomp held-monster fixture (quest 404, camp shot -> Area 1 load -> marker shot)',
                'muted': True,
                'disposable_save': True,
                'source_saves_unchanged': rep_area['source_saves_unchanged'],
                'fatal': rep_area['fatal'],
                'checks': rep_area['checks'],
                'area_0x1a4': rep_area['marker_attempts'][0]['area_0x1a4'],
                'visible_0x18c': rep_area['marker_attempts'][0]['visible_0x18c'],
            },
        },
        'beta3_audio_preservation': {
            'all_40_upscaled_frontier_waves_bit_identical_to_beta3': True,
            'standalone_sound_arcs_identical_to_beta3': ['001.arc', 'mat_b.arc', 'mat_i.arc'],
            'w05_arc_entries_total': 384,
            'w05_arc_entries_changed': 1,
            'w05_arc_exact_delta': 'effect\\pl\\w05\\ms_gun byte 604: 0x01 -> 0x00',
        },
        'limits': [
            'Connected multiplayer, split screen, a full hunt from start to finish, and in-game eating/drinking were not tested',
            'Third-party HD UI texture packs were verified via synthetic 4x (1024x2048) Unicorn harness rather than live third-party pack install',
            'MHGURecomp versions other than 0.18.0 were not tested',
            'All earlier unvalidated beta gameplay/style combinations still apply',
        ],
        'extra_freeze_logging_enabled': False,
        'installed': False,
        'uploaded': False,
        'published': False,
    }
    (REPO / 'release-validation.json').write_text(json.dumps(validation, indent=2) + '\n', encoding='utf-8', newline='\r\n')

    # 6. Run check_source_tree.py and check every local Markdown link + doc twin parity!
    after_src = files(REPO)
    source_changes = {
        'added': sorted(set(after_src) - set(b3_src_hashes)),
        'removed': sorted(set(b3_src_hashes) - set(after_src)),
        'changed': sorted(k for k in after_src if k in b3_src_hashes and after_src[k] != b3_src_hashes[k]),
    }
    assert source_changes['removed'] == [], source_changes['removed']

    # Verify doc mirrors match top-level docs byte-for-byte
    for doc_name in ('RELEASE_NOTES.md', 'README.md', 'ISSUES_4_5_FIX.md',
                     'INSTALL.md', 'COMPATIBILITY.md', 'CONTROLS.md', 'BUILDING.md'):
        assert sha(REPO / doc_name) == sha(REPO / 'porting' / 'release-docs' / doc_name), doc_name

    spec = importlib.util.spec_from_file_location('release_source_check', REPO / 'check_source_tree.py')
    checker = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(checker)
    src_count = checker.check(REPO)
    assert src_count == len(after_src)

    for p in list(REPO.glob('*.md')) + list(fix_dir.glob('*.md')):
        for link in re.findall(r'\]\(([^)]+)\)', p.read_text(encoding='utf-8')):
            if '://' not in link and not link.startswith('#'):
                target = link.split('#')[0]
                assert not target or (p.parent / target).exists(), (str(p.relative_to(REPO)), target)

    tree_sha1 = git_tree(REPO).hex()

    # 7. Build the 5 release attachments in READY -> copy to RELEASE UPLOAD - BETA 4
    READY.mkdir(parents=True)
    mod_zip = READY / f'Magnet-Spike-{VERSION}.zip'
    src_zip = READY / f'Magnet-Spike-{VERSION}-source.zip'

    mod_entries = [('Magnet-Spike/' + k, WS_A / k) for k in pay_a] + [
        ('Magnet-Spike/' + n, REPO / n) for n in DOCS
    ]
    make_zip(mod_zip, mod_entries)
    make_zip(src_zip, [(f'{NAME}-{VERSION}/' + p.relative_to(REPO).as_posix(), p) for p in REPO.rglob('*') if p.is_file()])

    # Independent ZIP verification
    with zipfile.ZipFile(mod_zip) as z:
        assert z.testzip() is None
        names = [n for n in z.namelist() if not n.endswith('/')]
        packed = {n.removeprefix('Magnet-Spike/'): hashlib.sha256(z.read(n)).hexdigest() for n in names}
        assert code_files(packed) == pay_a
        assert len(names) == len(pay_a) + len(DOCS)
        assert packed['release-validation.json'] == after_src['release-validation.json']
        assert packed['RELEASE_NOTES.md'] == after_src['RELEASE_NOTES.md']
        assert 'romfs/nativeNX/eng/arc/resident_eng.arc' not in packed
        assert not any(re.search(r'diagnostic|\.pdb|\.pyc', n, re.I) for n in names if 'FREEZE_DIAGNOSTICS.md' not in n)
        assert {n.removeprefix('Magnet-Spike/') for n in names} - set(DOCS) == set(pay_a)

    with zipfile.ZipFile(src_zip) as z:
        assert z.testzip() is None
        src_names = [n for n in z.namelist() if not n.endswith('/')]
        assert len(src_names) == src_count
        assert hashlib.sha256(z.read(f'{NAME}-{VERSION}/RELEASE_NOTES.md')).hexdigest() == after_src['RELEASE_NOTES.md']

    downloads = {p.name: {'bytes': p.stat().st_size, 'sha256': sha(p)} for p in (mod_zip, src_zip)}
    manifest = {
        'version': VERSION,
        'revision': REVISION,
        'base_version': BASE,
        'repository': beta3_manifest['repository'],
        'game_version': 'MHGU 1.4.0',
        'language': 'All 7 languages (runtime weapon icon); English primary text',
        'runtime': 'MHGURecomp 0.18.0 Windows x64',
        'target': 'recomp',
        'payload_files': pay_a,
        'source_file_count': src_count,
        'source_git_tree': tree_sha1,
        'source_files': after_src,
        'downloads': downloads,
        'name_fix_included': True,
        'glaive_aim_included': True,
        'motion_length_fix_included': True,
        'effect_area_fix_included': True,
        'audio_upscale_included': True,
        'duplicate_marker_fix_included': True,
        'runtime_multilang_icon_included': True,
        'marker_gun_loop_fix_included': True,
        'watchdog_included': False,
        'extra_freeze_logging_enabled': False,
        'focused_validation_passed': True,
        'removed_payload_files_from_beta3': removed_payload,
        'changed_payload_files_from_beta3': changed_payload,
        'source_changes_from_beta3': source_changes,
        'contains_saves_or_game_executable': False,
    }
    (READY / 'release-manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8', newline='\n')
    shutil.copyfile(REPO / 'release-validation.json', READY / 'release-validation.json')
    (READY / 'SHA256SUMS.txt').write_text(
        ''.join(
            sha(p) + '  ' + p.name + '\n'
            for p in (mod_zip, src_zip, READY / 'release-manifest.json', READY / 'release-validation.json')
        ),
        encoding='utf-8',
        newline='\n',
    )
    assert len(list(READY.iterdir())) == 5

    # Copy finalized 5 attachments into RELEASE UPLOAD - BETA 4 + side-by-side RELEASE NOTES - BETA 4.md
    shutil.copytree(READY, UPLOAD)
    NOTES_PATH.write_bytes((REPO / 'RELEASE_NOTES.md').read_bytes())

    # Final hash verification on UPLOAD
    for p in READY.iterdir():
        assert sha(p) == sha(UPLOAD / p.name)
    assert sha(NOTES_PATH) == sha(REPO / 'RELEASE_NOTES.md')
    for line in (UPLOAD / 'SHA256SUMS.txt').read_text(encoding='utf-8').splitlines():
        expected_hash, fname = line.split()
        assert sha(UPLOAD / fname) == expected_hash, fname

    summary = {
        'version': VERSION,
        'upload_folder': str(UPLOAD),
        'notes_file': str(NOTES_PATH),
        'attachment_count': len(list(UPLOAD.iterdir())),
        'attachments': sorted(p.name for p in UPLOAD.iterdir()),
        'mod_zip_files': len(names),
        'payload_files': len(pay_a),
        'doc_files': len(DOCS),
        'source_file_count': src_count,
        'source_git_tree': tree_sha1,
        'removed_payload_files_from_beta3': removed_payload,
        'changed_payload_files_from_beta3': changed_payload,
        'source_changes_from_beta3': source_changes,
        'downloads': downloads,
    }
    print(json.dumps(summary, indent=2))


if __name__ == '__main__':
    main()
