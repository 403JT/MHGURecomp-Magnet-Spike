# Magnet Spike + Tonfa v0.2.0-beta.1 — Validation & Provenance Details

Supplement to `RELEASE NOTES - v0.2.0-beta.1.md`. All items below reflect executed offline
checks or recorded live runs (`CORRECTIONS.md`).

## Re-package HF1: camera during Tonfa attacks, Unsheathed Dash off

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
- **Builds:** 3 fresh workspaces x 10 modes, byte-identical per mode; in every mode only
  `exefs/subsdk1` differs from generation 41 (IPS `e0acdae0…` and the other 195 release files
  unchanged, `0` new native sites). Release `subsdk1`:
  `532daef4c5ccfb28376211afb0fbf180e78739dc5c48edb7c80e0e47e1b4ffe9`.
- **Release proof re-run on the HF1 release module:** `0` dev logs, `124` enabled / `80`
  disabled families, `58` forge / `842` upgrade rows enabled-only, prototype and Magnet Spike
  unaffected, IPS sites identical (`183`).
- **Candidate gate:** Magnet Spike regressions `0`, layer suite `5/5`, contracts `169/170` (only the
  expected unmerged-candidate snapshot check fails).
- **Live:** `hf1-base-g41-q404` (first zip, control) vs `hf1-fix-q404` (this zip), quest 404 with
  *Gold Secure*, same script. Right stick held during an `X` attack: first zip `17°` of camera turn
  in 100 frames, this zip about `274°`; during an `X, X, X` combo: `3°` vs about `414°` in 150
  frames (this zip turns at the idle rate, about `2.75°` per frame). Double-tap of the movement
  stick: the first zip started the Unsheathed Dash, this zip stays in the normal drawn walk.

The sections below describe the first v0.2.0-beta.1 build (generation 41) and still apply
except where HF1 changed them.

## Offline build, binary, and safety verification

- **3x clean-room deterministic builds (30 total builds across 10 modes):**
  - All 9 existing build modes match generation 40 byte-for-byte.
  - `--release` built identically 3 times: `196` payload files under `Magnet-Spike/`,
    `97` native hooks / `183` IPS records (`0` new native sites vs generation 40).
  - `subsdk1`: `a1318ff91924032204350ffbaa00d34f3741baafb9def4f18436434a45f3e054`
  - `FB08F1D20FD1204FE7070672777F869B.ips`: `e0acdae0ccd8353024dd8f85d50f2800bad33c74754af86a7393e70aeff45d99`
- **Release binary & isolation proof (`release-validation.json`):**
  - `0` dev/test defines or log strings (`tonfa-smoke:`, `tonfa-combat:`, `tonfa-fx:`,
    `tonfa-snd:`, `OBSERVE`, `TEST_READY`, `WP_TF_CATALOG_TEST` absent). Only 4 rare
    non-per-frame Tonfa/category strings remain (1 forge-label load log + 3 once-only
    `environment_valid=0` safety gates).
  - `124/124` enabled families ready; `80/80` disabled families rejected on direct equip;
    `0` derive edges into disabled families; `58/58` forge recipes and `842/842` upgrade
    rows reference enabled families only.
  - Prototype *Faial Vishna* `(12, 137)` still resolves; Magnet Spike `(12, 1)` unaffected.
  - W22c guard state active (`g_tf_guard_proof = 3`); offline guard suite: `645` Unicorn
    checks.
- **Candidate regression & contract gates:**
  - Magnet Spike ARM32 regression suite: `0` regressions.
  - Multi-weapon layer suite: `5/5` passed.
  - Contracts: `169/170` passed (only the expected unmerged candidate source-snapshot
    provenance check fails prior to generation-41 merge).
- **Vanilla MHGU 1.4.0 uninstall proof (unpatched executable in Unicorn):**
  - `uPlayer` quest factory (`0x275b18`) returns `NULL` for `mClass = 5`.
  - Equipment info lookup (`0x13f03c`) returns `NULL` for type 25; equipment slot lookup
    (`0xdae68`) reads out of bounds into Chest armor (`2`), and icon/transform tables read
    out-of-bounds entries.

## Live MHGURecomp 0.18.0 runs (muted, disposable save copies)

Cited from `CORRECTIONS.md`:

- **Exact release payload (`r1`–`r3`):**
  - `r1-release-ms-q404`: quest 404 with Magnet Spike equipped (draw, attacks, MS HUD) — PASS.
  - `r2-release-tonfa-q404`: quest 404 with crafted *Gold Secure* (carry, draw, `X`/`A`
    attacks, mode switch; zero Tonfa dev-log lines in log) — PASS.
  - `r3-release-smithy`: smithy Great Sword list, page 3 `"Tonfa"`, 124-family list, craft
    and equip *Gold Secure*, model carried in village — PASS.
- **Tonfa smithy & catalog (`h1`–`h7`):**
  - `h1-smithy-first` / `h2-smithy-control`: identified and verified fix for the gen-32
    forge-category crash.
  - `h3-smithy-live1`: Great Sword and Tonfa lists open; *Gold Secure* crafted & equipped.
  - `h4-box-page2`: box page 2 visibility, Lv 1→2 upgrade (`1,360z` + Iron Ore), save and
    reload persistence.
  - `h5-live2`: `"Tonfa"` list header, 3D smithy preview, village carry of *Gold Secure*,
    Equipment Box sort order (after Bow, before Head armor).
  - `h6-goldsecure-q404`: quest 404 carry, draw, `X`/`A` combos, and mode switch with
    crafted *Gold Secure*.
  - `h7-full-sell`: full 124-family cohort — 4 forge pages (including family-66 *Ophion
    Tonfa "Flash"*), per-family 3D previews (*Void Stormtonfa*, *Cheren Estard*, *Sombrou*,
    *Gold Secure*), craft-to-box, and selling *Gold Secure* at Bherna Armory for `680z`.
- **Tonfa combat, HUD, FX/audio, guard, & coexistence (earlier gen13–gen37 runs):**
  - `gen13-tonfa-q404-b` & `gen13-ms-q404`: ground combos, Short/Long reach (`480/550/620`
    cm), Magnet Spike parity in the same build.
  - `w18-s0*-q404`: charges & EX Lv3; `w19-s1*-q404`: Steps & EX evades; `w20-s3b*-q404`:
    Unsheathed Dash & super-armor.
  - `w11r-hud-q404` & `w11r-icon-town`: HUD & weapon icons.
  - `w21-s4a2-q404`: jumps, moving draw, dash sheathe; `w23-s4b3-q404`: air combo
    `11→52→53→54` (`mount = 0`).
  - `w24-q404` & `w31t50-q404`: Sengoku Kenbu & Kaihou tiers `50 / 100 / 200`.
  - `w26` (arena 630): evade contact & recovery cancels; `w22c` (arena 630): held guard.
  - `w27-fxsnd-q404`: 3D FX & weapon sounds.
- **User-reported live play:**
  - The user played the gen30 test kit (`user-test-kit-gen30`) and reported the Ryuki burst
    and Kaihou boom damaging monsters.

## Source archive sanitization

When building `Magnet-Spike-Tonfa-v0.2.0-beta.1-source.zip` (`889` files), 4 local machine
path references across 3 scripts (`porting/audio-upscale/package_and_verify.py`,
`porting/audio-upscale/upscale_and_build.py`, `porting/prepare_public_launch.py`) were
replaced with portable relative paths/patterns, with `0` local paths and `0` game assets
remaining. Full file-by-file hashes are in `release-manifest.json`.
