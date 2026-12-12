# Source layout and local inputs

The source snapshot includes the modified pinned MHGU Definitive Edition source,
the local weapon module and Python build tools. Generated game assets and tables
are intentionally excluded from source control. The binary mod ZIP contains the
locally generated mod payload; neither archive includes a complete game/client,
game executable, credentials, save or test capture.

The source follows the development layout:

```text
porting/
  module/                         local compatibility/mechanics hooks
  tests/                          ARM test fixtures
  third_party/
    MHGU-Definitive-Edition-209959bcf08f9d54be25b92ba8b6346d70cd57d8/
      module/
      tools/
      weapons/magnet_spike/
  *.py                            local build and verification tools
  balance-policy.json
```

Read the pinned upstream `CONTRIBUTING.md`, `ARCHITECTURE.md`, and Magnet Spike
notes before building. Use your own MHGU 1.4.0 ExeFS/RomFS and Frontier ZZ source
inputs. Frontier formats/extraction are documented in the upstream weapon notes.
The external ReFrontier extraction tool is not bundled or relicensed here.

The current build tools expect the same local folder layout described by
`porting/prepare_frontier.py`, `sound_env.py` and `build_module.py`: MHGU game data
under `MHGURecomp.0.14.0/Windows-MHGURecomp/data/`, the runtime/toolchain source
tree under `MHGURecomp-master/`, and extracted Frontier inputs under the pinned
converter's ignored `dump/mhf/`. These are **development paths**, not a requirement
to use MHGURecomp 0.14.0 when playing the released mod.

Required tools include Python, NumPy, Unicorn, Capstone, Pillow, soundfile,
Clang/LLD and the audio conversion dependencies documented by the source.
Locally generated input manifests/reports must be regenerated from your own
files. The historical QA scripts also depend on local run fixtures and receipts;
those private captures and saves are not part of the source release.

The build stages are input extraction/audit, base asset conversion, model
catalogue/smithy assets, sound conversion, command rebuilding and module linking.
See the respective scripts' entry points and upstream source notes. This alpha
does not claim a tested one-command clean-room source build.

`package_public_release.py` packages the historical alpha.1 build. It refuses unknown
payload files and creates a source-only repository staging tree and separate
release attachments. It does not publish anything by itself.

`package_feedback_release.py` stages alpha.2 from the tested cumulative
feedback candidate, preserving all 56 payload files and checking the matching
validation receipt. `FEEDBACK_FIXES.md` describes the changes and remaining
reports. Historical old/new regression comparisons require the locally kept
source checkpoints; they are not bundled with game inputs, saves or captures.

## Combined alpha.5 source

The production merge is exactly seven files relative to original alpha.3:
porting/module/smithy.c (names), ms.h/ms_act.c/ms_class.c in the pinned weapon's
module (aim), and msmot.py/msbuild.py/msfx.py in its tools (motion lengths).
They match their respective completed release sources exactly. No stall
watchdog or additional runtime mechanics were introduced.

Normal build_module.py consumes the included name and aim code. Asset generation
uses the included corrected converters, including weapon hand-holder and effect
timing lengths. The frame-wait guard rejects motions too short for their waits.
The published binary was linked in an isolated workspace, then supplied with
the exact two accepted alpha.4 motion archives; all other 52 RomFS files match
original alpha.3. Independent in-memory builds reproduced those motion lists
from the included converter source.

test_aim.py delegates to test_glaive_aim.py once generated local inputs exist.
The new prepare/build/test/verify/exercise/package_combined_release.py tools and
prepare_combined_docs.py record this publication workflow. They require the
local prior release snapshots, licensed inputs, toolchain and test fixtures;
they are provenance tools, not a clean-room one-command installer. The normal
working output and the other agent's stall-fix folder were not modified.

The release contains a source-only check_source_tree.py and semantic validation
receipts. Game inputs, generated tables, converted assets, saves, captures and
runtime executables remain excluded from the source ZIP. See the matching
release-manifest.json attached to the release for every source and payload hash.

`porting/test_effect_area.py` is the compiled regression for the effect area byte (ms.h `ms_post`, ms_act.c `post_at`). It compiles `tests/effect_area_harness.c` against both the current source and `tests/legacy-beta1/` (the beta.1 `ms.h` / `ms_act.c`, which must reproduce the defect) and runs them under Unicorn like the other compiled regressions. `porting/effect-area-fix/` holds the live-memory probe scripts and the disassembly helpers used to confirm the cause in game; they assume the development work-folder layout.

`porting/audio-upscale/` contains the isolated Beta 3 weapon audio restoration and HQ DSP-ADPCM pipeline (`dsp_encode_hq.c`, `upscale_and_build.py`, `package_and_verify.py`, `package_beta3.py`). It reads local Frontier `we13.snd` / `wk400.snd` and the beta.2 archives read-only, replaces only the 40 Frontier Magnet Spike waves in `001.arc`, `mat_b.arc`, `mat_i.arc`, and `w05.arc`, and keeps `exefs/subsdk1`, the `.ips` patch, and all other RomFS assets byte-identical to beta.2.

`porting/test_marker_carrier.py` (with `tests/marker_carrier_harness.c`), `porting/test_icon_tex.py` (with `tests/icon_tex_harness.c`), and `porting/test_gun_efl.py` are the compiled/archive regressions for Issues #4 and #5. `porting/module/icon_tex.c` provides the runtime `ms_local_icon_tex` hook (`0xb518a0`) that replaces `resident_eng.arc`. `porting/issues-4-5-fix/` holds the isolated build, verification, and packaging scripts for `v0.1.0-beta.4`.

## Forge plugin output

`build_module.py --release --forge` writes the module as a Forge plugin,
`romfs/nativeNX/plugins/magnet_spike.nro`, into `porting/output/release-forge`.
That mod folder has no `exefs/subsdk1`, and its IPS holds only the word patches, so
it can load beside another mod that ships a `subsdk1` (MHGU Definitive Edition).
The hooks go through Forge's `forge_hook_create`, where a second hook on one function
is chained. `porting/forge_codegen.py` and `porting/module/forge_plugin.c` describe
how. The normal build is unchanged by it. The RomFS files are the same for both.
