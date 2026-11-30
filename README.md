# Magnet Spike for MHGURecomp

Bring Frontier's **Magnet Spike** to Monster Hunter Generations Ultimate as an additional craftable weapon category. Switch between Cutting and Impact forms, mark monsters, move with magnetic attraction and repulsion, and build toward Magnetise and magnetic pin finishers.

All fourteen original weapon classes and the original Great Sword tree remain available. This is an experimental port with GU adaptations; full Frontier parity is still in progress.

**Current public package: Beta 7.5.** This README describes the MHGURecomp release. Its matching source and complete documentation are included with the release downloads.

[Download Beta 7.5](https://github.com/403JT/MHGURecomp-Magnet-Spike/releases/tag/Magnet-Spike-v0.2.3-beta.7) · [Watch the trailer](https://youtu.be/p3nbBdvC3DU?si=ApiMDIyX8Fa5GNaP) · [Discord — bugs and suggestions](https://discord.gg/XRjyKzkPsX)

## Download

| File | Use |
| --- | --- |
| [Magnet-Spike-v0.1.0-beta.7.5.zip](https://github.com/403JT/MHGURecomp-Magnet-Spike/releases/download/Magnet-Spike-v0.2.3-beta.7/Magnet-Spike-v0.1.0-beta.7.5.zip) | Play the mod with MHGURecomp. |
| [Magnet-Spike-v0.1.0-beta.7.5-source.zip](https://github.com/403JT/MHGURecomp-Magnet-Spike/releases/download/Magnet-Spike-v0.2.3-beta.7/Magnet-Spike-v0.1.0-beta.7.5-source.zip) | Matching Beta 7.5 source for developers. |
| `SHA256SUMS.txt`, `release-manifest.json`, `release-validation.json` | Download checksums, file inventory and recorded validation, attached to the same release. |

The Beta 7.5 files are currently attached to the release tagged `Magnet-Spike-v0.2.3-beta.7`. Choose the **beta.7.5** filenames linked above; the release title/tag has not been renamed.

## New in Beta 7.5

**The magnetised Finishing Slash extra hit now lands with the swing.** Earlier betas triggered it during the wind-up. It now occurs about **0.3 seconds after the main hit**, with unchanged extra-hit damage. Being knocked out of the wind-up, or losing Magnetise before the swing, means the extra hit does not occur.

Beta 7's roll, follow-up and walk windows are retained and still count from the main hit; the recorded tests found that the extra hit landed before those exits opened. Only the code module changed from Beta 7: the executable patch and all RomFS assets are unchanged.

This update also retains Beta 7's faster exits and damage/meter retune, Beta 6's Frontier HUD, Beta 5's balance and Magnetic Pin rework, and the earlier model, audio, aiming and bug fixes below.

## Features

### A separate smithy weapon tree

- **Magnet Spike category** on the smithy's third weapon-category page. Craft and upgrade through the normal equipment menus.
- **136 weapon families, 959 upgrade levels and 95 forge recipes** based on the Great Sword tree. Materials, quantities, prices, unlock requirements and upgrade branches follow that progression.
- **40 Frontier weapon models**, assigned across related families. Upgrades within a family retain their model until branching to a different appearance.
- Existing Great Swords retain their own equipment records, recipes and names.
- The 13 requested Great Sword-related display names now use **Magnet Spike**, including Avidya, Tigrex, Alatreon and Elderfrost. Most other names retain their **MS** prefix.
- Correct sharpness capacity for crafted weapons, normal Whetstone sharpening and Sharpness +1/+2 support.
- Retuned weapon and move damage: raw attack uses **95–106%** of the matching Great Sword baseline according to rarity, and element uses **90%**. Damage, KO/stun and meter gains are tuned separately. The balance target is roughly 5–10% slower than the other melee weapons' average in the controlled Guild/no-Hunter-Arts benchmarks; it is not a prediction for every hunt or equipment set.
- The public release uses normal crafting progression; it does not inject equipment into hunter saves. Existing Magnet Spikes need no recrafting when updating.

### Cutting and Impact combat

- **Cutting form:** vertical and horizontal chains, Upslash, Finishing Slash, Magnetic Double Slash, Retreat Slash and aerial downslash routes.
- **Impact form:** swipes, horizontal chains, Suplex, Magnetic Double Swipe and Triple Strike with charged, uncharged and overcharge releases.
- Form switching from neutral and transform attacks during supported combo windows.
- Magnetic Assault leaps, magnetic evasions, evasion follow-ups and Impact Magnetic Shock attacks.
- Timed guards/counters and their follow-up routes, including drawing directly into Impact Guard.
- Ordinary drawing, sheathing, rolls, sprint rolls and moving/post-roll attacks adapted to GU.
- Recovery and exits timed against GU's other melee weapons: you commit through the hit, then can roll, follow up or walk sooner than in Beta 5/6. The extra combo-end delays from earlier betas have been removed.
- Four restored animation lengths, including the late Double Slash X+A follow-up that previously stalled and three previously skipped opening animations. Current damage and exit timing include the later balance passes.

Typical Beta 7/7.5 exit windows are:

| Exit | Typical timing after the hit |
| --- | --- |
| Roll, magnetic evasion, Retreat Slash, attraction or repulsion | About 0.5 seconds |
| A supported follow-up attack | About 0.45–0.47 seconds |
| Walking by tilting the stick | About 1.65 seconds; shorter moves can end first |

Frontier's own earlier windows are kept. Combo finishers retain their own roll/follow-up timing, typically 0.6–0.75 seconds, with Suplex around 1.2 seconds. The Finishing Slash windows count from its main hit, rather than its delayed extra hit. Attacks and rolls still register while the stick is held. Utility moves can still be walked out of; the Triple Strike charge cannot.

The faster cadence comes with a damage and meter retune. Impact walking-overhead and neutral Upslash loops were reduced, Cutting opening hits were strengthened, and finishers/transform/post-roll attacks were adjusted. KO, movement-gauge and Magnetise gains were reduced where needed to keep their build-up per second close to the previous balance. Small Magnetic Shock spot hits do not apply element or status.

### Marking and magnetic movement

- Fire a magnetic marker at a large monster, then use **attraction** to approach or **repulsion** to move away.
- Attraction follow-up aerial attacks in both forms, with an approach-cancel input.
- **Insect Glaive-style aiming:** normal third-person camera, native pink centre cursor and the game's normal right-stick camera settings.
- A separate **five-bar movement gauge**. Magnetic movement and many R attacks consume gauge; changing form and firing a marker do not.
- **Magnetic Pin:** build a monster's magnetisation and activate your form's Magnetise, then take the double-attack follow-up into a monster hold and mash X/A toward its finisher. See the two requirements below.
- **Magnetise:** charge Cutting and Impact independently by landing attacks, then activate the form's boost and supported extra hits for approximately **80 seconds**. Natural expiry gives a **100-second cooldown**; spending it on a pin leap allows immediate recharge instead.

### Magnetic Pin requirements

Pinning now needs both **a ready monster** and **active Magnetise for your current form**:

1. Damage builds magnetisation on each large monster independently: **18% of its maximum HP** for the first pin, then **+8 percentage points** for each later pin on that monster (26%, 34%, and so on). Damage dealt while it is pinned does not build the next pin. A steady purple orb above its back signals that it is ready.
2. Activate your form's Magnetise with **R+Minus**. Hold R and press X for Magnetic Double Slash/Swipe, release X while keeping R held, then press X+A in its pin follow-up window. The double attack and leap each use one movement-gauge bar.
3. Starting the leap **spends Magnetise even if it misses**. The form immediately starts charging again from empty, with no cooldown. Magnetise that would expire during the double attack or leap is held until that move finishes.
4. Catch a ready monster and tap X/A during the hold. The HUD shows progress toward the Pin Finisher; completing it triggers FINISH and refills the movement gauge. The finisher does **not** charge Magnetise.

Uneven-ground launch handling is corrected. A missed Impact pin leap still returns the hunter to Cutting form. The pin uses an adapted GU monster hold; its progress bar represents progress toward the finisher, rather than Frontier's time-left display.

### Models, sound and weapon icons

- Frontier weapon models and **40 converted Frontier sound waves**, including swings and magnetic effects.
- Beta 3's 48 kHz audio restoration is retained: corrected decoding overshoots, cleaned sound tails and improved DSP-ADPCM encoding.
- A custom weapon icon and Frontier's own Magnet Spike HUD, described below.
- Runtime weapon-icon painting for all seven game-language icon atlases: English, Spanish, French, German, Italian, Simplified Chinese and Traditional Chinese.
- Icon scaling for supported RGBA8 HD UI atlas layouts, with populated icon cells preserved. Third-party HD packs have not been tested live in game; compressed or differently arranged atlases are not covered by that support.

### Frontier Magnet Spike HUD

Frontier's art and animation data now draw the weapon HUD **under the sharpness gauge**. Charge Blade keeps its original gauge.

| HUD element | Meaning |
| --- | --- |
| Five-segment movement bar | Pink fill, glinting full bars, fill flashes and a spend flash |
| Blue / red / grey horseshoe | Marker within 14 m for repulsion / more than 14 m and less than 40 m for attraction / neither range |
| Bright and dim form icons | Current Cutting/Impact form while drawn; other form or sheathed state dimmed |
| Grey / yellow / pulsing-red icon outline | Magnetise below half charge / at least half / ready |
| Purple glow and sparks / red cross | Magnetise active / cooldown |
| Pin struggle bar, X/A buttons and FINISH burst | Pin progress, button presses and finisher activation |

The horseshoe indicates **distance only**; you still need gauge and stamina for movement. During a pin, the magnet slides along the progress bar and the monster's head turns red near completion. Aiming retains the native Insect Glaive pink cursor.

### Earlier fixes retained

- Duplicate floating marker effects: keep tracked effects alive correctly and defer cleanup until newly created effects can be stopped.
- Marker-shot gun model: correct the looping emitter so the hand piece despawns after firing.
- Effects after area changes: stamp new effects with the hunter's current area so shots, markers and particles remain visible.
- Stop pending Magnetic Shock damage and owned hitboxes when the attack is interrupted.
- Preserve active hunter weapon state and advance remote recovery/effect tasks through their appropriate update path.
- Suppress the conflicting online quick-message shortcut for the local Magnet Spike hunter. These remote-path fixes do not establish connected multiplayer support.
- Retain the sprint-roll, sheathed guard-draw, sharpness, weapon-name, aim and animation-length corrections from earlier releases.

## Essential controls

These are **Switch button labels**: **X = top face**, **A = right face**, **B = bottom face**, **Y = left face**. **R is the right shoulder; ZR is the right trigger.** Map them through MHGURecomp's input settings.

| Action | Input |
| --- | --- |
| Draw / sheathe | X while sheathed / Y while drawn, outside a combo |
| Basic attack chains | X or A; supported follow-ups also use X+A |
| Switch form | Minus from drawn neutral |
| Roll / sheathed sprint roll | B / hold R + movement, then B |
| Draw into Impact Guard | R+X+A while sheathed |
| Magnetic Double Slash / Double Swipe | R+X while drawn |
| Magnetic Assault | R+X+A from drawn neutral |
| Timed guard | Hold R, press ZR just before an incoming hit |
| Aim / shoot marker | Hold ZR without R / ZR+A |
| Attraction | ZR+X with a marker more than 14 m and less than 40 m away |
| Repulsion | ZR+B with a marker within 14 m |
| Attraction follow-up / cancel | X / B during the approach |
| Activate Magnetise | R+Minus when that form is charged |

Attraction and repulsion require stamina and one movement-gauge bar. Distances are measured to the attached marker and change as the monster moves. Magnetic Pin additionally requires a ready monster and active Magnetise, and uses two movement-gauge bars across its double-attack/leap sequence. R+X+A from neutral is not the complete pin route.

The **Beta 7.5 ZIP contains its matching `CONTROLS.md`**, including complete combo routes, pin instructions and HUD explanations. Use that guide for the current mechanics; the repository's older controls document predates these changes.

## Install or update

**Target:** your own MHGU **1.4.0** game data, English, on official Windows x64 **MHGURecomp 0.18.0** through its built-in mod loader. Recent gameplay checks used a separate development benchmark runtime; see the testing scope below. Seven-language weapon-icon support does not imply complete translation or validation of the whole mod or HUD in every language.

1. Close MHGURecomp and back up your save folder. The default Windows location is `%APPDATA%\MHGURecomp\save\`; a custom Save folder setting takes precedence.
2. Extract `Magnet-Spike-v0.1.0-beta.7.5.zip`.
3. Put its **Magnet-Spike** folder in MHGURecomp's **mods** folder:

   ```text
   MHGURecomp/
     mhgurecomp.exe
     mods/
       Magnet-Spike/
         exefs/
         romfs/
         README.md
   ```

4. Enable Magnet Spike in the normal Mods settings and restart the game.
5. Visit the smithy, open the third weapon-category page and select Magnet Spike. Recipes follow normal unlock progression.

When updating, **move the whole previous Magnet-Spike folder outside `mods`**, then install the new folder and keep only one copy enabled. Replacing the folder also removes obsolete HUD files from older betas. Existing equipment needs no recrafting or save editing. The standard mod loader handles the files; no custom game executable, launcher, supplied save or save editor is required.

Other mods providing `subsdk1`, overlapping executable patches or new-weapon allocations require explicit integration. Other code-mod combinations are not certified. For removal, use a pre-mod save backup: loading a save containing Magnet Spike equipment without the mod has no validated migration path. The ZIP's `INSTALL.md` contains the full update and rollback guidance.

## Testing and remaining limits

The Beta 7.5 release records:

- **39/46 successful regression scripts**, with no new failures relative to Beta 4–7. Seven pre-existing unsuccessful scripts remain; this is not an entirely passing suite.
- **8/8 Finishing Slash checks** and **25/25 exit-window checks**, including all three Finishing Slash variants, Magnetise gating, one extra hit per swing and exits opening after it. All 12 deliberately planted extra-hit bugs were caught.
- Two isolated builds with identical payloads, matching the version tested in game.
- Muted gameplay tests using copied saves: **27 magnetised Finishing Slashes** each produced one extra hit during the swing, about 0.32 seconds after the main hit; **53 without Magnetise** produced none. Rolls, Retreat Slash and Magnetic Double Slash exits were included, along with controlled Cutting kills using pins.

**Those fresh gameplay checks used a 0.16.0 development benchmark build and a held monster. Official 0.18.0 was last tested live with Beta 4, not Beta 7.5.** Earlier HUD, balance, aim, effect and area-transition checks supply historical evidence; they were not all repeated for this update.

Connected multiplayer, split screen, a full hunt against a moving monster, live third-party HUD/HD UI packs, every hunting-style/input combination, other game languages and emulators/Switch hardware remain unverified for this build. The post-Guard-Counter Finishing Slash was covered by compiled tests but not fresh live gameplay, and fresh weapon-rarity coverage is rarity 5. Other freeze causes and the intermittent parry report are not ruled out. Full Frontier parity remains in progress.

The matching release ZIP includes `release-validation.json` for the recorded scope, plus detailed controls and notes. `release-manifest.json` and `SHA256SUMS.txt` are attached to the release for file-integrity checks.

## Report a problem

[Open a GitHub issue](https://github.com/403JT/MHGURecomp-Magnet-Spike/issues) or use [Discord](https://discord.gg/XRjyKzkPsX). Include the mod filename/version, MHGURecomp version, operating system, quest/monster, weapon form, hunting style and input sequence, plus the expected and actual result. A short clip and a reviewed game log help reproduce a problem. Keep saves, game files, keys and credentials out of reports.

## Source and credits

**For Beta 7.5 development, use the matching source ZIP linked above.** The current `main` code snapshot still identifies itself as alpha.5 and predates Beta 7.5; this README describes the released package. The source ZIP contains the corresponding code, converters, build tools and documentation, with game assets, audio, executables, saves and test captures excluded. Existing repository guides such as [BUILDING.md](BUILDING.md) describe the development layout.

The weapon code and converters derive from Scrimas's [MHGU Definitive Edition](https://github.com/Scrimas/MHGU-Definitive-Edition), pinned to `209959bcf08f9d54be25b92ba8b6346d70cd57d8`, with local porting changes. Code is **GPL-3.0-or-later**; see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

[MHGURecomp](https://github.com/morerokk/MHGURecomp) is a separate project. Monster Hunter content belongs to Capcom; the code license does not license that content. Use your own game data. Full games, Frontier clients, saves and credentials are not included in the source repository.
