# Compatibility — v0.1.0-beta.4

- **Game:** Monster Hunter Generations Ultimate 1.4.0, English, title
  `0100770008DD8000`, executable build ID `FB08F1D20FD1204FE7070672777F869B`.
- **Runtime tested:** official Windows x64 MHGURecomp **0.18.0**, using its
  built-in `mods/<folder>/exefs` and `romfs` loader. No modified executable or
  external launcher is required to play the release.
- **Compiled & native checks of this release:** compiled ARM32 regressions passed 34/41 (0 regressions vs beta.3's
  31/38), including the new marker-carrier (9/9), 7-language + 4x HD UI icon painter (34/34), and gun EFL (6/6)
  suites plus the Beta 2 effect-area regression (58/58). Three clean-room builds produced byte-identical payloads.
  Muted live MHGURecomp tests on official 0.18.0 (`MHGU_LANG=es`) and the held-monster fixture verified Spanish &
  English runtime icon painting, gun despawn, >10 s marker survival, Attraction/Repulsion cleanup, and Beta 2's
  camp-to-Area-1 effect-area fix. All 40 Beta 3 upscaled weapon sound waves are preserved bit-for-bit.

Earlier releases supply historical evidence for sharpness/Whetstone use,
smithy/progression, six-style aiming, ordinary sprint-roll/guard-draw and remote
state/marker diagnostics. Those are not fresh full-play tests of this combined
build. Connected multiplayer, a new full hunt, all styles on the combination,
human assessment of the restored lead-ins and mouse aim remain unvalidated. This release did not test third-party HD UI texture packs live in game (verified via 4x 1024x2048 Unicorn harness),
eating or drinking in game, split screen, or Recomp versions other than 0.18.0 (one reporter used 0.18.3).
The reproduced Double Slash follow-up stall is fixed; other freezes and the
unconfirmed parry report are not ruled out.

This is an experimental **Recomp** package. Switch emulators, Switch hardware,
other game versions/languages, operating systems and older/future Recomp
versions are outside the tested target. Enable only one Magnet Spike package.
Multiple mods supplying subsdk1 or overlapping patches/new weapon allocations
need explicit integration; no other mod combination is certified.

See [INSTALL.md](INSTALL.md), [RELEASE_NOTES.md](RELEASE_NOTES.md) and the exact
payload/test record in release-validation.json.
