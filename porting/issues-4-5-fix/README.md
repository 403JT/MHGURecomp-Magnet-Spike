# Issues #4 and #5 fixes (v0.1.0-beta.4)

See [ISSUES_4_5_FIX.md](../../ISSUES_4_5_FIX.md). These scripts record the isolated workspace build,
compiled ARM regression comparison, RomFS `ms_gun` single-byte patch, live MHGURecomp verification, and
release packaging for v0.1.0-beta.4. No game assets, audio, textures, binaries, saves, or captures are stored here.

- `make_ws_beta4.py`, `run_build_beta4.py`, `run_tests_beta4.py`: isolated clean-room workspace builder and
  regression comparison against v0.1.0-beta.3.
- `patch_romfs_beta4.py`: applies the single-byte `effect\pl\w05\ms_gun` `EM17[+0x0c]` (`0x01 -> 0x00`)
  fix to `w05.arc` (preserving all 383 other entries including all 40 Beta 3 upscaled sound waves) and removes
  `resident_eng.arc`.
- `repro_bugs_live.py`, `verify_beta4_live_combat.py`, `verify_beta4_spanish_attract.py`,
  `verify_beta4_area_change.py`: muted live MHGURecomp verification scripts (disposable save copies only).
- `package_beta4.py`: validates 3x clean-room determinism, assembles the five v0.1.0-beta.4 release attachments,
  and runs `check_source_tree.py`.
