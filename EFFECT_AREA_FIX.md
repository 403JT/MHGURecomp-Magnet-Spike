# Effect-area fix — v0.1.0-beta.2

## Symptom

After a loading screen (a new area), the weapon's visual effects were not drawn: the small hand piece that
appears when the pin is fired, the projectile, the magnetic marker on the monster and other particles. The
shot itself still worked (it hit, the marker was applied). Testers reported that the effects came back in an
area where the hunter ate or drank, and stayed correct when returning to that area, so they looked intermittent.

## Cause

Every game effect carries the map area it was created in. The game keeps that area in the effect (+0x1a4)
and, while the effect's area flag is set, draws it only while that area is the current one; an effect with
any other area stays alive but is invisible.

The weapon created its effects through the hunter's own reusable effect request. The game stamps that
request's area byte with the hunter's area at the first effect created through it and then leaves it alone;
only some of the game's own effects write the current area into it again (the game code that does so was
found, three places; testers reported that eating and drinking bring the weapon's effects back, but the code
was not tied to item use). The weapon's position-based effects (the projectile and the marker) copied that same
byte. So after the first area change every new effect was created in the previous area and was not drawn.

## Fix

`ms_post()` in `weapons/magnet_spike/module/ms.h` now writes the hunter's current area (`hunter+0x1054`, the byte
the weapon's sound code already used) into the request before every effect post, and `post_at()` in `ms_act.c`
no longer copies the stale byte. Every other byte of every request is unchanged. The compiled difference is in
the functions that inline the posting helpers; the executable patch and all RomFS assets are unchanged.

## What was checked

- On beta.1, in the real game (official 0.18.0), a camp, next-area, camp round trip with no memory edits: the
  hand piece is drawn at camp, not drawn in the new area (it carries the camp's area), drawn again back at camp.
  The monster marker behaves the same way. On this build both are drawn at every stop.
- A compiled test (`porting/test_effect_area.py`, 58 checks) runs the real posting code for
  the hand piece, projectile, marker and joint posts: the beta.1 source reproduces the stale area, the fixed source posts
  every effect in the current area, and the requests are otherwise byte-identical.
- The beta.1 module is rebuilt byte for byte from its source in an isolated workspace; the fixed module was built three
  times with identical output; the other compiled regression scripts give the same results as before.
- All 160 move actions were entered in game on both builds and posted the same effects.

## Not changed on purpose

The marker still ends when its monster is in a different area from the hunter (Frontier's behaviour). Sounds already
used the hunter's current area and are not affected. An effect that already exists when the area changes keeps the
area it was created with (only new effects use the new one); the marker already ends whenever its monster and the
hunter are in different areas, and the projectile lives only a few seconds.

## Limits

Item use was not run in game; connected multiplayer, split screen, other MHGURecomp versions and a full hunt were
not tested.
