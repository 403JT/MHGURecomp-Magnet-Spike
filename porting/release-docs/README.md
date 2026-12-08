# MHGURecomp Magnet Spike — v0.1.0-beta.4

Adds Magnet Spike as its own smithy weapon category in MHGU 1.4.0 on official Windows MHGURecomp 0.18.0.
This release builds on v0.1.0-beta.3 and fixes GitHub Issues **#4** and **#5**: eliminates duplicate floating
magnetic marker orbs, paints the Magnet Spike weapon icon dynamically at runtime for all 7 game languages
and HD UI scales (removing `resident_eng.arc` from the payload), and fixes the marker-shot gun model
(`ms_gun`) hovering permanently after firing. All 40 Beta 3 upscaled 48 kHz weapon sounds, the Beta 2
effect-area fix, the 13 weapon-name corrections, Glaive-style aim, and animation-length fixes are
preserved.

Use **Magnet-Spike-v0.1.0-beta.4.zip** with official Windows MHGURecomp 0.18.0's built-in mod loader.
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
