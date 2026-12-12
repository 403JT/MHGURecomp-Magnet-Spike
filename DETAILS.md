# Magnet Spike + Tonfa — v0.4.3 technical details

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

## Generation and payload

Snapshot: gen47-after-L2-VFX3.json, SHA256 b36a2daa63387fe2d713e62b39a9d3f843e9003e323a0311c95d7f5e10212804.
Release subsdk1: 262a4d0a64bf0443bd1c1d5fdd8e6dea49543cd02206369878e0d4472940cf83. IPS: 3fc644df8d3f71e5b96773153740b61aa505302c86e8fd0a866ed4c9e2839e3d.
Registry:04d19eb73618bc1ee17d6c582a738be9d060d8cbaef1431d070fce4fef1c131c; only TF_PEL content hash changes.
ARC:c951a62ee26def980ebc19a5a153c2d6b1f8e4218e4d62debb9af06ba1c95f94;19 materials and one PEL member change.
The release IPS changes11 accepted words. Across all10 modes,75 occurrences at15 existing sites are accepted; sites/lengths and102 hooks/188 records stay unchanged.
Three fresh release builds match all196 payload files and ELF hashes;170 legacy+4 VFX3 contracts and332 verification checks pass.

## Extracted-zip live evidence

  - Retry disclosure: Kenbu passed on attempt3 overall (second authorized retry); attempt1 r043-q404-kenbu-elz failed with no124 hit and a divergent opening, and attempt2 r043b-kenbu-elz-a1 failed with no124 hit and an early014->028 chain. Passing attempt3 matches the first12 actions of r042 and contains the124 hit. HUD/EX passed on attempt2 overall (first retry); attempt1 r043-q404-hud-ex failed its early second-evade capture threshold (3.43->2.83 bars, then2.54 at the final shot). Passing retry shows4.81->3.96 and3.99->3.14 early EX drops, unchanged Combo during evades, and Combo-only timer expiry.
  - Kenbu/Kaihou: PASS (r043b-kenbu-elz-a2),057->125->058 and124-damage burst, 38 logged hits, noFATAL.
  - HUD/EX: PASS (r043b-hud-ex-a1), both ZR evades, EX drops4.81->3.96 and3.99->3.14; Combo unchanged by evades and emptied only by its timer.
  - ledge: PASS (r043-q721-ledge), exit0/noFATAL, source save/data unchanged, game closed and cache removed.
  - ms313-town: PASS (r043-ms313-town), exit0/noFATAL, source save/data unchanged, game closed and cache removed.
  - ms313-q404: PASS (r043-ms313-q404), exit0/noFATAL, source save/data unchanged, game closed and cache removed.
  - msctrl-q404: PASS (r043b-msctrl-q404-a1), exit0/noFATAL, source save/data unchanged, game closed and cache removed.
  - Swing arcs: PASS (r043b-swing-arcs-a1), gold save/quest404, no dummy; pale grey crescent visible beside hunter in x01/x11/x21/x31. MotionFX0->8, lastPEL3020, proxy_cap_drops0 and pel_null_drops0. Only action14/X individually watched.

The swing-arc sheet is `evidence/swing-arcs-sheet.png` in the mod zip and release evidence directory. Sound was not checked audibly: the harness is muted. Live coverage remains action14/X for regular swing trails.

## Earlier build: v0.4.2

# Magnet Spike + Tonfa v0.4.2 — Validation & Provenance Details

Supplement to `RELEASE NOTES - v0.4.2.md`. Every figure below is taken from a saved
artifact in the repository (cited in parentheses next to each figure). Items marked
*offline* were run on the compiled game code in an ARM emulator (Unicorn) with the game
services stubbed, not in the game; items marked *live* were run in MHGURecomp 0.18.0.

## v0.4.2 (generation 46 — Tonfa visual effects)

- **Version & base provenance (`contracts/source-snapshots/gen46-after-L2-VFX2.json`, `contracts/accepted/L2-VFX2-merge.json`):**
  - Release version: **v0.4.2** (requested by the project owner, 2026-12-10).
  - Published source snapshot: `gen46-after-L2-VFX2.json`, SHA-256
    `4833d8a1498593747dd2fb63d34d4d1d818e156c93f126fce8c08f30f4497084` (`891` files).
  - Parent: `gen45-after-L2-FIXD.json` (v0.4.1), SHA-256
    `9e8ce75339b2d1cb0dbf0bd81b9ab812e988e4b87ffa72f5acd6aaaa09f8e4b4`.
  - Changes vs v0.4.1: **`3`** source files modified, **`0`** added, **`0`** new native hook sites:
    `tf_fx_sound.c` (a validated tracker that moves hunter-attached effects every tick) and
    `tf_fx_sound.h` (three counters), plus `wp_resource_registry.json` (the content hash of the effect
    placement data); and **one asset**: `tf01.arc`, whose single changed member `effect\pel\pl\tf01_000`
    carries `118` effect placement records with `354` changed bytes (transform mode, offsets
    `0x36`, `0x38`, `0x39` of 59 world-posted effects in both record lists). The other `12` ARC files are unchanged
    (`contracts/accepted/L2-VFX2-bundle/producer/pel-data-proof.json`).
  - Patch inventory (`contracts/patch-manifest.json`, `contracts/patch-history/gen46/recipe-words.json`):
    **`102` hooks / `188` IPS records**, unchanged from v0.4.1. The release IPS file is
    byte-identical to v0.4.1's; the release payload differs from v0.4.1's only in `exefs/subsdk1` and
    `romfs/nativeNX/arc/player/quest/tf01.arc` (`ips_identical_to_v0_4_1`, `scratch/R042/binary-and-compat-proof.json`).
  - Asset revision: registry revision 46 (`contracts/asset-history/revisions.json`); the generation-45 revision is
    archived intact in `contracts/asset-history/gen45`.
- **Cause (dev finding):** all 70 Tonfa effect placement records were built with transform mode `0` ("follow the
  post's target"); a world post has no target, so the engine built each effect at the record position, the
  world origin. World-posted records now use mode `3` (copy the request world position into the effect), and
  the effects posted on the hunter keep mode `0` and are moved every tick by the tracker.
- **Deterministic builds (`scratch/R042/payload-compare.json`, `contracts/build-modes/gen46-L2-VFX2.json`):**
  - 3×10 integration builds (`dev-l2vfx2-w0-g46-20261210-{a,b,c}`) and 2 fresh packaging
    workspaces (`dev-pkg042-a`, `dev-pkg042-b`, `--target recomp --release`) all match
    byte-for-byte across all **`196`** payload files (`2` ExeFS + `194` RomFS).
  - Release `exefs/subsdk1`: `b2ddc6a9ecf3e30b5bdda48cde3cb66263d6e92d535bc487a86a7b7a0288892e`.
  - Release `exefs/FB08F1D20FD1204FE7070672777F869B.ips`: `e0761bb830e9bfe2bb05ede705371661ee0fb75913ba0502a089f42522c3795f`.
  - Release ELF (`magnet-spike.elf`): `8a885424fb9448fad501890a961e4eea7227b361c218ea3430381f6e2dd8ccc3`.
- **Published test gate (`contracts/verification.json`):**
  - Magnet Spike ARM32 regression suite: **`0` regressions** (`no_regressions: true`, no change versus the stored baseline).
  - Multi-weapon layer suite: **`5/5` passed**.
  - Contract suite: **`170/170` passed** (`0` failures, `0` errors).
  - Canonical verification receipt (`contracts/verification.json`): **`324/324` checks PASS** (`all_passed: true`).
- **Release binary safety & v0.4.1 → v0.4.2 save compatibility (`scratch/R042/binary-and-compat-proof.json`):**
  - `0` forbidden dev/test log strings in the release ELF/`subsdk1`; the same `4` rare
    non-per-frame safety/forge-load strings as v0.4.1 remain.
  - `124` enabled / `80` disabled Tonfa families, `0` derive edges to disabled families,
    `80/80` disabled families rejected on direct equip; `58` forge recipes and `842` upgrade rows;
    prototype *Faial Vishna* `(12, 137)` works; Magnet Spike `(12, 1)` unaffected; guard active.
  - Versus v0.4.1 (`ws/dev-pkg041-a`): all `204` Tonfa base rows, all `1552` level
    rows, the `124/80` family IDs, the `58` / `842` recipes and `193` of the `194` RomFS files are
    byte-identical; the only difference is `tf01.arc`.
- **Effect verification (development builds, `pkg/L2/VFX2/live.json`, `pkg/L2/VFX2/evidence/`):**
  - `vfx2b-kenbu` *(live)*: final build (PEL world tail + attach-only tracker): Kenbu barrage and the screen-filling Kaihou boom render at the target; no FATAL; counters tracked 86 / child moves 596 / dropped 0.
  - `vfx1g-codegal` *(live)*: tracker-only build, all 47 code FX posted through the real runtime paths: attached (charge), ground and world posts land at the hunter.
  - `vfx2g-tail` *(live)*: tail-data-only build (no tracker for world posts), same 47-effect gallery: world posts land at the hunter.
  - Not played live as complete moves: the charge hold / EX release and the aerial ki blast; the hand auras
    (placement records `2058`–`2062`) were not visible in any test.
- **Live checks of the packaged v0.4.2 zip (`pkg/L2/REL042/live.json`):**
  - Extracted `Magnet-Spike-Tonfa-v0.4.2.zip` into `runs/r042-extracted-zip/Magnet-Spike` (`196/196` exefs/romfs files verified byte-identical to `ws/dev-pkg042-a`; the released zip carries the same `196` files and differs from the extracted preliminary zip only in the documentation files).
  - `r042-q404-kenbu-elz` (PASS, exit `0`, `0` dev logs, `37` dummy hits, Elzeacta Lv5): Short -> Long (`R+X`) -> Short (`R+A`), Ryuki Finisher (`X+A`), Sengoku Kenbu (`R+X+A`) flurry and Kaihou boom (`124` damage, identical to v0.4.0-beta.1 and v0.4.1 on the same weapon); the screenshots show the white slash-arc barrage during the flurry, the gold Kaihou burst, and a large white ground burst at the end; EX row drained and Combo row filled during the flurry. Effects now appear at the hunter - in v0.4.1 they were created at the world origin and could not be seen.
  - `r042-q404-hud-ex` (PASS, exit `0`, `0` dev logs, `36` dummy hits, Gold Secure, Control Type 1): `R` alone and `R+Y` both gave `0010:018` (frames `3683` and `3810`); `ZR` at frames `3937` and `4901` gave `0010:159` then `0010:077`; displayed EX row `4.2` -> `3.39` bars after the first `ZR`, `3.43` -> `2.54` after the second; displayed Combo row `3.5` throughout both evades, `0.0` after the timer ran out (bar counts are approximate, measured from the screenshots).
  - `r042-q721-ledge` (PASS, exit `0`, `0` dev logs): fall `0010:706` at frames `3515` and `3714`, landing `0010:037` at frames `3539` and `3726` (`24` / `12` frames), idle `0001:000` afterwards; one ledge (Area 1) only. (A first run of this check reported the game as still open only because the tester's own game copy was running at the time; it was repeated.)
  - `r042-ms313-town`, `r042-ms313-q404` (PASS, exit `0`, `0` dev logs): equipment record `k=0` = type `12`, id `45`, level `7` (attack `313`); Magnet Spike on the back in the village, drawn and moved normally in quest 404 (a disposable save with that weapon equipped on the female hunter). `r042-msctrl-q404` (PASS): control Magnet Spike id `4` Lv `6` drawn normally.

---

## Earlier build: v0.4.1 (generation 45 — bug-fix release)

- **Version & base provenance (`contracts/source-snapshots/gen45-after-L2-FIXD.json`, `contracts/accepted/L2-FIXD-merge.json`):**
  - Release version: **v0.4.1** (requested by the project owner, 2026-12-10).
  - Published source snapshot: `gen45-after-L2-FIXD.json`, SHA-256
    `9e8ce75339b2d1cb0dbf0bd81b9ab812e988e4b87ffa72f5acd6aaaa09f8e4b4` (`891` files).
  - Parent: `gen44-after-L2-UI1.json` (v0.4.0-beta.1), SHA-256
    `b2d5b86eb9cce77ebaeb9ec33f2cd40560ef1c37ccf50916ef00c7cd96bf8a04`.
  - Changes vs v0.4.0-beta.1: **`7`** source files modified, **`0`** added, **`0`** new native hook
    sites (`DECISIONS.md` rows 114–118):
    - `tf_hud.c` (gauge rows, D114), `tf_commands.c` and `tf_native.c` (EX Evade on `ZR`, Hunter Art 3
      suppression and removal of the three air waits, D115 / D117);
    - `tf_catalog_models.c`, `wp_core.c` and `tf_combat.c` (Magnet Spike T-pose bug: equipment scans
      stop at 7 records instead of 8);
    - `tf_common.c` (drawn-fall landing and safety limit, D118).
  - Patch inventory (`contracts/patch-manifest.json`, `contracts/patch-history/gen45/recipe-words.json`):
    **`102` hooks / `188` IPS records**, unchanged from v0.4.0-beta.1. The release IPS file is
    byte-identical to v0.4.0-beta.1's; only `exefs/subsdk1` differs in the release payload.
- **Deterministic builds (`scratch/R041/payload-compare.json`, `contracts/build-modes/gen45-L2-FIXD.json`):**
  - 3×10 integration builds (`dev-l2fixd-w0-g45-20261210-{a,b,c}`) and 2 fresh packaging
    workspaces (`dev-pkg041-a`, `dev-pkg041-b`, `--target recomp --release`) all match
    byte-for-byte across all **`196`** payload files (`2` ExeFS + `194` RomFS).
  - Release `exefs/subsdk1`: `3e151d7ad1062582de53fb8d02de52b5153f6258da5346c8a3f6ce9de68179b6`.
  - Release `exefs/FB08F1D20FD1204FE7070672777F869B.ips`: `e0761bb830e9bfe2bb05ede705371661ee0fb75913ba0502a089f42522c3795f`.
  - Release ELF (`magnet-spike.elf`): `f1ce64156c12a48fc219f422a6efd4c0ddb304f7cdc41d9a4976ea8f04f410c8`.
- **Published test gate (`contracts/verification.json`, `scratch/L2FIXD-merge/published-gate.out`):**
  - Magnet Spike ARM32 regression suite: **`0` regressions** (`no_regressions: true`, no change versus the stored baseline).
  - Multi-weapon layer suite: **`5/5` passed**.
  - Contract suite: **`170/170` passed** (`0` failures, `0` errors).
  - Canonical verification receipt (`contracts/verification.json`): **`317/317` checks PASS** (`all_passed: true`).
- **Release binary safety & v0.4.0-beta.1 → v0.4.1 save compatibility (`scratch/R041/binary-and-compat-proof.json`):**
  - `0` forbidden dev/test log strings in the release ELF/`subsdk1`; the same `4` rare
    non-per-frame safety/forge-load strings as v0.4.0-beta.1 remain.
  - `124` enabled / `80` disabled Tonfa families, `0` derive edges to disabled families,
    `80/80` disabled families rejected on direct equip; `58` forge recipes and `842` upgrade rows;
    prototype *Faial Vishna* `(12, 137)` works; Magnet Spike `(12, 1)` unaffected; guard active.
  - Versus v0.4.0-beta.1 (`ws/dev-balrel-g44-a`): all `204` Tonfa base rows, all `1,552` level
    rows, the `124/80` family IDs, the `58` / `842` recipes and all `194` RomFS files are
    byte-identical.
- **Fix verification (offline unless stated):**
  - **Gauge rows (D114)** (`research/FIX1-implementation.md`): `14/14` checks per build mode, including
    the real Combo timer expiry (bottom row empties, top row keeps its bars), the real EX Evade spend
    (top `3 → 2`, bottom unchanged) and the Sengoku Kenbu drain/flurry; `123/123` HUD compatibility checks.
    *Live* (`fixc-tonfa-hud`, `pkg/L2/FIXD/live.json`): top row = EX, bottom row = Combo; one `ZR`
    EX Evade took the top row from `3` bars to `2` with the bottom row unchanged; the Combo timer
    ending emptied only the bottom row.
  - **`ZR` EX Evade (D115)**: `44/44` checks per build mode (`ZR` in Control Type 1 and Type 2/3 in all five
    stick directions and while holding Guard; `Y` alone = Sheathe; `R+Y` = Guard only; `Y` before `R` = no
    EX; only Hunter Art 3 is cleared). *Live* (Control Type 1): `ZR` started the EX Evade twice and each cost
    one bar; `R` alone and `R+Y` produced the identical motion (`0010:018`) and left the gauges unchanged.
  - **Air waits removed (D117)**: the cancel/motion tables are byte-identical to v0.3.0-beta.1, so a zero wait
    restores that timing; `147/147` cancel rows of the 13 affected actions open at their raw frame and the
    `113` kept delayed rows match v0.4.0-beta.1 bit for bit (`pkg/L2/FIX1/proofs/d117-execution-proofs.json`,
    summarised in `research/FIX1-implementation.md`). Not timed in game; the air-loop damage figures in the
    release notes are model estimates.
  - **Drawn-fall landing (D118)** (`pkg/L2/FIXD/proofs/d118-fall-execution-proofs.json`, `research/FIX3-implementation.md`):
    the compiled fall code run on `12` cases in each of the default, combat and release builds (descending ground
    that stuck forever in v0.4.0-beta.1 lands in `13–20` ticks; the safety limit ends a fall that can never land at
    tick `151`), plus `2052` flat or rising ground cases per build identical to v0.4.0-beta.1 and `36` descending
    cases all landing. *Live* (`fixd-fall-base` vs `fixd2-fall-cand`, quest 721, draw and walk off the Area 1
    ledge): v0.4.0-beta.1 stayed in the falling motion `0010:706` until a button was pressed; v0.4.1 landed with
    `0010:037` `24` frames later and returned to idle.
  - **Magnet Spike T-pose (Bug 6)** (`research/FIX2-implementation.md`, `pkg/L2/FIXD/evidence/fixc-bug6-live.json`):
    `31` side-by-side cases on the release ELF (all the broken cases now return no Tonfa owner; the Tonfa-at-slot-0
    cases are bit-for-bit identical) and a `1,680`-state equivalence sweep whose only differences are the
    expected ones. *Live*: a Magnet Spike with attack `313` (id `45`, level `7`; broken in v0.4.0-beta.1) was
    drawn in the village and in quest 404 without the T-pose; a control Magnet Spike was unaffected. Not tested: the reporter's own save, and MHGURecomp 0.18.3.
- **Live checks of the packaged v0.4.1 zip (`pkg/L2/REL041/live.json`):**
  - Extracted `Magnet-Spike-Tonfa-v0.4.1.zip` into `runs/r041-extracted-zip/Magnet-Spike` (`196/196` exefs/romfs files verified byte-identical to `ws/dev-pkg041-a`; the released zip carries the same `196` files and differs from the extracted preliminary zip only in the documentation files).
  - `r041-q404-hud-ex` (PASS, exit `0`, `0` dev logs, `39` dummy hits, Gold Secure, Control Type 1): `R` alone and `R+Y` both gave `0010:018` (frames `3694` and `3821`); `ZR` at frames `3948` and `4911` gave `0010:159` then `0010:077`; displayed EX row `3.85` -> `3.0` bars after the first `ZR`, `3.04` -> `2.16` after the second; displayed Combo row `3.5` throughout both evades, `0.0` after the timer ran out (bar counts are approximate, measured from the screenshots).
  - `r041-q404-kenbu-elz` (PASS, exit `0`, `0` dev logs, `40` dummy hits, Elzeacta Lv5): Short -> Long (`R+X`) -> Short (`R+A`), Ryuki Finisher (`X+A`), Sengoku Kenbu (`R+X+A`) flurry and Kaihou boom (`124` damage; v0.4.0-beta.1 gave `124` on the same script and weapon); EX row drained and Combo row filled during the flurry.
  - `r041-q404-modes-kenbu` (PASS, exit `0`, `0` dev logs, `38` dummy hits): the same script with the low-attack Gold Secure; completed without crash or freeze.
  - `r041-q721-ledge` (PASS, exit `0`, `0` dev logs): fall `0010:706` at frames `3523` and `3723`, landing `0010:037` at frames `3547` and `3735` (`24` / `12` frames), idle `0001:000` afterwards; one ledge (Area 1) only.
  - `r041-ms313-town`, `r041-ms313-q404` (PASS, exit `0`, `0` dev logs): equipment record `k=0` = type `12`, id `45`, level `7` (attack `313`); Magnet Spike on the back in the village, drawn and moved normally in quest 404 (a disposable save with that weapon equipped on the female hunter). `r041-msctrl-q404` (PASS): control Magnet Spike id `4` Lv `6` drawn normally.

## Earlier build: v0.4.0-beta.1 (generation 44 — Tonfa balance + equipment menus)

- **Version & base provenance (`contracts/source-snapshots/gen44-after-L2-UI1.json`, `contracts/accepted/L2-UI1-merge.json`):**
  - User-confirmed release version: **v0.4.0-beta.1** (`DECISIONS.md` row 113).
  - Published source snapshot: `gen44-after-L2-UI1.json`, SHA-256
    `b2d5b86eb9cce77ebaeb9ec33f2cd40560ef1c37ccf50916ef00c7cd96bf8a04` (`891` files).
  - Changes vs `v0.3.0-beta.1` (generation 42, `ea6e724a52947ab4a9245f9fa39f830d5fbfa376da36109961a435c3ca61954e`):
    - Generation 43 (`contracts/accepted/L2-BAL-merge.json`): `13` Tonfa module files, `0` new native sites (Tonfa balance pass, `DECISIONS.md` rows 91–109).
    - Generation 44 (`contracts/accepted/L2-UI1-merge.json`): `8` files (`6` modified, `2` added: `l2_ui1.c`, `l2_ui1.h`), `+5` accepted native hook sites (`0x57edac`, `0x57ee34`, `0x58000c`, `0x585888`, `0xdbe74`) per `contracts/accepted/L2-UI1-reservations-gen43.accepted.json` (equipment-menu stats & defense bonus, `DECISIONS.md` rows 97, 110–112).
  - Patch inventory (`contracts/patch-manifest.json`, `contracts/patch-history/gen44/recipe-words.json`):
    **`102` hooks / `188` IPS records** (`+5` hook sites vs generation 42's `97` hooks / `183` records).
- **Deterministic builds (`scratch/BALREL-w/payload-compare.json`, `contracts/build-modes/gen44-L2-UI1.json`):**
  - 3×10 integration builds (`dev-l2ui1-w0-g44-20261209-{a,b,c}`) and 2 fresh packaging workspaces (`dev-balrel-g44-a`, `dev-balrel-g44-b`, `--target recomp --release`) all match `ws/dev-orch-g44` byte-for-byte across all **`196`** payload files (`2` ExeFS + `194` RomFS).
  - Release `exefs/subsdk1`: `b78841d3ff2ca05980703efa7086ff46db7d7a5a94ddcd666f302c847fd47826`.
  - Release `exefs/FB08F1D20FD1204FE7070672777F869B.ips`: `e0761bb830e9bfe2bb05ede705371661ee0fb75913ba0502a089f42522c3795f`.
  - Release ELF (`magnet-spike.elf`): `7ecd808f86dc47a5e8d7ad78a08e6489522f6c8e03c9509fb19d13b2339146f1`.
- **Published test gate (`contracts/verification.json`, `contracts/accepted/L2-UI1-merge.json`):**
  - Magnet Spike ARM32 regression suite: **`0` regressions** (`no_regressions: true`).
  - Multi-weapon layer suite: **`5/5` passed**.
  - Contract suite: **`170/170` passed** (`0` failures, `0` errors).
  - Canonical verification receipt (`contracts/verification.json`): **`311/311` checks PASS** (`all_passed: true`).
- **Release binary safety & gen42→gen44 save compatibility (`scratch/BALREL-w/binary-and-compat-proof.json`, `scratch/BALREL-w/doc-audit.json`):**
  - `0` forbidden dev/test log strings in release ELF/`subsdk1`; only the `4` rare non-per-frame safety/forge-load strings remain.
  - `124` enabled families, `80` disabled families (`49` needing `w11t1` + `31` only reachable via disabled families, `research/L2H-disabled-families.csv`), `0` derive edges to disabled families, `80/80` disabled families rejected on direct equip.
  - `58` forge recipes and `842` upgrade rows (enabled-only); prototype *Faial Vishna* `(12, 137)` works; Magnet Spike `(12, 1)` unaffected; W22c guard active (`true`).
  - Save/item compatibility vs `v0.3.0-beta.1` (gen42 `ws/dev-orch-hf1-a`): all `204` Tonfa type-25 base rows, all `1,552` level-row identities, all `124/80` enabled/disabled family IDs, all `58` forge / `842` upgrade recipes, and all `194` RomFS files are byte-identical; only catalog raw (`+12`) and element/status (`+16/+18`) stat values changed.
  - Defense bonus catalog audit (`scratch/BALREL-w/doc-audit.json`): `18` enabled Tonfa families have a defense bonus ranging from `+10` to `+60` (`10` families have `+10` at their lowest level, `5` families have `+60`).
- **Tonfa balance verification (`balance/bal2e-results.json`, `pkg/L2/BAL/live.json`):**
  - Mode raw multiplier: Short `104%` (`+4%`), Long `111%` (`+11%`).
  - Long-hunt amortised charm-equivalent DPS (normal sharpening at green; measured clean mean whetstone time `9.2469 s` across `6` runs/mode): Short **`45.00`** (fixed-HP mean `46.80`), Long **`44.61`** across all `6` runs / **`45.58`** across `5` clean runs (fixed-HP mean `46.00` all `6` / `47.55` clean `5`; per `balance/bal2e-results.json` `full_kills.note_l1_anomaly`, `bal2e-fks-l1` had a `7.5 s` item-bar scroll stall on sharpen #2: `18.102 s` vs `9.14–9.33 s` on all other sharpens), inside the Magnet Spike band `44.2–46.2`.
  - Unsharpened full kills: Short **`34.72`**, Long **`37.92`** charm-eq DPS.
  - Top 10 repeatable loops on a still monster: **`0`** loops above `46.2`; strongest loop mean **`44.95`** (`short_loop4`, 3-run mean of `45.58 / 44.63 / 44.63`).
  - Normal raw combos (`9` routes): **`35.51–44.04`** charm-eq DPS (`long_x` `35.51` to `long_inf` `44.04`; elemental infinite `elem_inf` `54.02`).
  - Magnet Spike control (`proof_ms`): raw `333`, naked DPS `45.68`, per-hit damage identical to gen42 (`true`).
- **Equipment-menu & skill proofs (`pkg/L2/UI1/native-proof.json`, `pkg/L2/UI1/d111-skills-unicorn.json`, `pkg/L2/UI1/live.json`):**
  - Whole-function Unicorn execution proofs: **`95/95`** non-type-25 cases (`Head`, `GS`, `MS`, `DB`, `Prowler`, `19` cases each) bit-identical vs both unpatched MHGU 1.4.0 and gen43; `7/7` type-25 panel scenarios match Dual Blades; `Blademaster` hunter-type label (`0x58000c`) and `MAX` crown badge (`0x585888`) match Dual Blades.
  - Defense bonus live proof (`pkg/L2/UI1/live.json`): naked base defense `1` -> `61` (`+60` delta) on both Tonfa *Wicked Sting* and Dual Blades *Maat Shu*.
  - Element display & combat parity (`pkg/L2/UI1/live.json`, `pkg/L2/UI1/d111-skills-unicorn.json`): *Elzeacta* Lv5 displays Fire `19` (was `34` in gen43) across status, equip summary, and equipment box (the Guild Card lists the equipped Tonfa by name and did not crash); naked per-hit damage on quest 404 dummy is identical (`26 / 22 / 18 / 24 / 32`); native skills (`0xe2db4 -> 0xe690c`) apply cleanly to displayed element (`Fire 19 + Fire Atk +1 = 23`, `+2 = 26`).
- **Live checks of the packaged v0.4.0-beta.1 zip (`pkg/L2/BALREL/live.json`):**
  - Extracted `Magnet-Spike-Tonfa-v0.4.0-beta.1.zip` into `runs/balrel-extracted-zip/Magnet-Spike` (`196/196` payload files verified byte-identical to `ws/dev-orch-g44`).
  - `balrel-town-menus` (PASS, exit `0`, `0` dev logs): Smithy Forge Dual Blades (`Petrified Daggers`, Attack `60`), Magnet Spike (`MS Petrified Blade`, Attack `61`), Tonfa (`Gold Secure`, Attack `61`; `Maverick House`, Attack `147`); Smithy Equipment Box `Elzeacta` Lv5 (`330` / Fire `19` / MAX), `Veira Estarze` Lv1 (`85` / Ice `11` / Def `+12`), `Wicked Sting` Lv3 (`307` / Def `+60` / Purple) side-by-side with DB `Ma'at Shu` Lv3 (`330` / Def `+60`) and prototype `Faial Vishna` Lv1.
  - `balrel-town-elz-equip` (PASS, exit `0`, `0` dev logs): equipped `Elzeacta` Lv5 shows matching Attack `330`, Fire `19`, Sharpness bar, `MAX` crown, and `Blademaster` across Town Status, Town Equipment (Pages 1/5 & 2/5), Smithy Box, and in-quest Status.
  - `balrel-q404-combat` (PASS, exit `0`, `0` dev logs): draw, X combo with right-stick camera turn (`-55.4°` mod 360, about `415°` over `150` frames at the `2.77°/f` idle rate vs `124.7°` in `45` frames; `+0x1434 = 1010...`), Long switch (`R+X`), and movement double-tap remaining drawn walk (`group 0x2 / 0x1, action 0` — Unsheathed Dash off).
  - `balrel-q404-kenbu-ryuki` (PASS, exit `0`, `0` dev logs, `37` dummy hits): Short -> Long (`R+X`) -> Short (`R+A`), Ryuki Finisher (`X+A`), Sengoku Kenbu (`R+X+A`) flurry -> Kaihou boom (`124` damage; target `125` = `38%` of `330`, delivered `1` lower by rounding); no crash or freeze.

---

## Historical details — earlier builds (v0.3.0-beta.1 / HF1 and v0.2.0-beta.1)

The sections below describe **v0.3.0-beta.1** (published from the generation 42 HF1 build) and
the earlier **v0.2.0-beta.1** (generation 41) build. They are kept as history; where a later
build changed balance, menu stats, hooks (`97 -> 102`), IPS records (`183 -> 188`), or payload
hashes, the later section above supersedes them.

### Earlier build: v0.3.0-beta.1 / HF1 (generation 42 — camera during Tonfa attacks, Unsheathed Dash off)

- **Cause (camera):** while a Tonfa move was running, the Tonfa input code zeroed the hunter's
  command words `+0x1424..+0x1443`. Only the first half (`+0x1424..+0x1433`) is the weapon's own
  input set; the second half (`+0x1434..+0x1443`) is the game's system-input set, where the right
  stick's camera directions 1-4 are stored (written by `0x27f0fc`, read by the quest camera through
  hunter vtable slot 186, `0x285ee8`). The fix clears only `+0x1424..+0x1433`, as Great Sword and
  Magnet Spike leave the system set alone during attacks.
- **Unsheathed Dash:** in the release build the double-tap detector is not run. It is the only
  source of the dash input, so Dash, Dash Attack, Dash Jump and Dash Sheathe cannot start.
- **Source delta:** one file vs generation 41 (`porting/module/tf_native.c`). Compiled release
  code checked: `input()` no longer calls the dash detector; the zero store at `+0x1424` is
  16 bytes (the first zip stored 32).
- **Builds (generation 42):** 3 fresh workspaces x 10 modes, byte-identical per mode; in every mode only
  `exefs/subsdk1` differed from generation 41 (IPS `e0acdae0…` and the other 195 release files
  unchanged, `0` new native sites). Generation 42 release `subsdk1`:
  `532daef4c5ccfb28376211afb0fbf180e78739dc5c48edb7c80e0e47e1b4ffe9`.
- **Live (`pkg/L2/HF1/live.json`):** `hf1-base-g41-q404` (control) vs `hf1-fix-q404` (HF1), quest 404 with
  *Gold Secure*, same script. Right stick held during an `X` attack: `17°` vs about `274°` of camera turn
  in 100 frames; during an `X, X, X` combo: `3°` vs about `414°` in 150 frames (`2.74–2.77°`/frame).
  Double-tap of the movement stick stayed in normal drawn walk (no dash).

### Earlier build: v0.2.0-beta.1 (generation 41 — initial Tonfa release)

- **3x clean-room deterministic builds (30 total builds across 10 modes):**
  - `--release` built identically 3 times: `196` payload files under `Magnet-Spike/`,
    `97` native hooks / `183` IPS records (`0` new native sites vs generation 40).
  - Generation 41 `subsdk1`: `a1318ff91924032204350ffbaa00d34f3741baafb9def4f18436434a45f3e054`
  - Generation 41 `FB08F1D20FD1204FE7070672777F869B.ips`: `e0acdae0ccd8353024dd8f85d50f2800bad33c74754af86a7393e70aeff45d99`
- **Vanilla MHGU 1.4.0 uninstall proof (unpatched executable in Unicorn, `scratch/L2REL/compat-vanilla.json`):**
  - `uPlayer` quest factory (`0x275b18`) returns `NULL` for `mClass = 5`.
  - Equipment info lookup (`0x13f03c`) returns `NULL` for type 25; equipment slot lookup
    (`0xdae68`) reads out of bounds into Chest armor (`2`), and icon/transform tables read
    out-of-bounds entries.
- **Earlier live MHGURecomp 0.18.0 runs (`CORRECTIONS.md`):**
  - Exact gen41 release payload: `r1-release-ms-q404`, `r2-release-tonfa-q404`, `r3-release-smithy`.
  - Tonfa smithy & catalog (`h1`–`h7`): `h1-smithy-first`, `h2-smithy-control`, `h3-smithy-live1`,
    `h4-box-page2`, `h5-live2`, `h6-goldsecure-q404`, `h7-full-sell`.
  - Tonfa combat, HUD, FX/audio, guard, & coexistence (gen13–gen37): `gen13-tonfa-q404-b`,
    `gen13-ms-q404`, `w18-s0*-q404`, `w19-s1*-q404`, `w20-s3b*-q404`, `w11r-hud-q404`,
    `w11r-icon-town`, `w21-s4a2-q404`, `w23-s4b3-q404`, `w24-q404`, `w31t50-q404`, `w26`,
    `w22c`, `w27-fxsnd-q404`, and user test-kit report `user-test-kit-gen30`.

## Source archive sanitization

When building `Magnet-Spike-Tonfa-v0.4.2-source.zip` (`892` entries: `891` generation-46
source files plus `DETAILS.md`, with player docs synced from the release package), `4` local
machine path references across `3` scripts (`porting/audio-upscale/package_and_verify.py`, `porting/audio-upscale/upscale_and_build.py`, `porting/prepare_public_launch.py`) are replaced
with portable relative paths/patterns, with `0` local user paths and `0` game assets remaining
(`release-manifest.json`, `pkg/L2/REL042/release-proof.json`).


## Source archive sanitization

When building `Magnet-Spike-Tonfa-v0.4.3-source.zip` (`892` entries: `891` generation-47
source files plus `DETAILS.md`, with player docs synced from the release package), `4` local
machine path references across `3` scripts (`porting/audio-upscale/package_and_verify.py`, `porting/audio-upscale/upscale_and_build.py`, `porting/prepare_public_launch.py`) are replaced
with portable relative paths/patterns, with `0` local user paths and `0` game assets remaining
(`release-manifest.json`, `pkg/L2/REL043/release-proof.json`).
