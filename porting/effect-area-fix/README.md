# Effect-area fix (v0.1.0-beta.2): evidence tools

See [EFFECT_AREA_FIX.md](../../EFFECT_AREA_FIX.md). These scripts were run from the development work folder
(`claude-stall-fix/beta1-fix`, official 0.18.0, muted, disposable saves); their paths assume that layout and need
adapting for another checkout. They read the game's own memory and code locally; no game data is stored here.

- `area_lib.py`: reads the bytes that decide whether an effect is drawn (the engine's current area, the hunter's area, the
  hunter's reusable request byte, an effect proxy's area / flags / visible byte) from a running session.
- `exercise_area_roundtrip.py`: camp, next area, back to camp with no memory edits; reads the hand piece at each stop.
- `exercise_area_effects.py`, `walk_area.py`, `probe_area.py`: single-step variants (natural / simulated / real load; walk and watch the bytes).
- `exercise_marker_area.py`: the monster marker after a real area change, using the built-in held-monster fixture.
- `gudis.py`, `scan_off.py`, `scan_imm.py`: read-only ARM disassembly / scan helpers over the decoded game image.
- `effect-area-fix.patch`: the exact source change relative to beta.1 (the two production files).
- `package_beta2.py`: how this release was assembled and which evidence it cites.
