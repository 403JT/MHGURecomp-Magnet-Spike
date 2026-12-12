# Magnet Spike + Tonfa Controls — v0.4.3

Combos below use **Switch button labels** by position (`+` = pressed together, `→` = next
input during the follow-up window).

| Switch | Position | Xbox |
| --- | --- | --- |
| X | Top face | Y |
| A | Right face | B |
| B | Bottom face | A |
| Y | Left face | X |
| R | Right shoulder | RB |
| ZR | Right trigger | RT |
| Minus | Minus / Select | View / Back |

---

# Part 1 — Tonfa Controls

Craft and equip a Tonfa from the **Tonfa** smithy category (16th category, weapon-category
page 3, right beside Magnet Spike).

## Core mechanics & HUD

- **HUD placement:** Directly under the sharpness bar (`1x` scale), showing your active
  **Short / Long** mode icon, the two gauge rows and the active timer ring:
  - **Top blue row = EX (Dodge) gauge:** spent by EX Evade, the EX-armed charge release and
    Sengoku Kenbu; it is not lost when the timer runs out.
  - **Bottom red/yellow row = Combo gauge:** fills on hits, `+4%` attack per bar (up to `+20%`
    at 5 bars) and `+5%` Ryuki buildup weight per bar; it empties when the timer ring runs out.
- **Short Mode (`R+A`):** Faster gauge fill (`1.2x`), `+4%` attack, agile close-range
  strikes, Short-mode follow-ups and aerial finishers.
- **Long Mode (`R+X`):** Extended pile-bunkers with longer reach, `+11%` attack, `+1 KO` per
  hit, Long charge attacks, and Long aerial finishers.
- **Hitstop & Exhaust:** Standard MHGU hitstop; 0 exhaust damage.

## Drawing, movement, modes, and defense

| Move | Input |
| --- | --- |
| Standing draw | `X` while sheathed |
| Moving draw attack | Move + `X` while sheathed |
| Sheathe | `Y` while drawn (neutral / after combos) |
| Switch to Long Mode | `R+X` while drawn |
| Switch to Short Mode | `R+A` while drawn |
| Directional Step (ground or air) | `B` + movement stick (can double-step) |
| EX Evade (ground or air; spends 1 EX bar) | `ZR` + stick (centered stick = Forward EX; never sheathes). `R+Y` no longer does anything. With GU Control Type 2/3 (Guard on `ZR`) it moves to `R` |
| Held Guard | Hold `R` (Frontier recoil/recovery/release; GU Guard Up / unblockable rules) |
| Guard Points | Active automatically during the 12 attacks that carry Guard Points |

The Unsheathed Dash (double-tap of the movement stick) and its Dash Attack, Dash Jump and Dash
Sheathe are switched off in this version. The camera (right stick) works during all Tonfa moves.

## Ground attacks, charges, and finishers

| Move | Input |
| --- | --- |
| Basic combo chain | `X → X → X → ...` |
| Kick / alternate combo | `A → A` (and mix-ins from `X` chains or post-Step) |
| Thrust Charge (Lv1 / Lv2 / Lv3) | Hold `X`, release at desired charge level |
| EX-Armed Charge Release (spends 1 EX bar) | **Hold `X` first**, then press `R` while charging, then release |
| Long Mode Charge | Available from Long-mode follow-ups (hold `X`) |
| **Ryuki Finisher** | `X+A` (ground or air) — detonates built-up Head / Body / Tail Ryuki charges |
| **Sengoku Kenbu → Kaihou** | `R+X+A` — drains EX gauge in a rapid flurry, ending in the Kaihou boom (10% / 20% / 38% of weapon attack by tier) |

## Aerial combat

| Move | Input |
| --- | --- |
| Jump / Vault Evade | `R+B` while drawn (neutral or mid-combo where allowed) |
| Aerial Bounce Combo | `X → X → X` in mid-air (bounces off monster hits; no mount buildup) |
| Air Step | `B` + stick in mid-air |
| Air EX Evade (spends 1 EX bar) | `ZR` + stick in mid-air |
| Aerial Mode / Glide / Fast Landing | Mode-specific `A` / `R+X` / `R+A` / `X+A` routes in mid-air |

---

# Part 2 — Magnet Spike Controls

Craft and equip a Magnet Spike from the **Magnet Spike** smithy category (15th category,
weapon-category page 3).

## Drawing, movement, and switching

| Move | Input |
| --- | --- |
| Draw while standing | `X` |
| Moving Cutting draw attack | Move + `X` while sheathed |
| Draw into Impact Guard | Hold `R`, press `X+A` while sheathed |
| Sheathe | `Y` while drawn, outside a combo |
| Ordinary roll | `B`, without aiming or holding `R` |
| Sprinting roll while sheathed | Hold `R` + movement, then `B` |
| Switch Cutting / Impact | `Minus` from drawn neutral |
| Transform attack | `Minus` during a horizontal attack's follow-up window |
| Aerial attack | `X` during a jump (Cutting downslash or Impact falling swings) |

Sheathing resets the active Magnet Spike form to Cutting.

## Cutting form

| Move | Input |
| --- | --- |
| Full vertical route | `X → X → X` (Vertical 1 → Upslash → Vertical 2; or `X+A` for Upslash) |
| Full horizontal route | `A → A → A` (Horizontal 1 → 2 → 3) |
| Finishing Slash | `X+A` after Vertical 2 or Horizontal 3 (magnetised extra hit lands on the swing) |
| Magnetic Double Slash | `R+X` |
| Magnetic Assault leap | `R+X+A` from neutral |
| Retreat Slash | `R+B` |
| Magnetic Evasion (two variants) | `R+Y` or `R+A` (follow up with `X` for Evasion Upslash) |
| Timed Guard Counter | Hold `R`, press `ZR` just before an incoming hit (`X` or `X+A` follow-ups) |

## Impact form

| Move | Input |
| --- | --- |
| Down Swipe / Suplex | `X` / `X+A` from neutral |
| Triple Strike / Charged Strike | Stationary `A → A → A` (hold 3rd `A` and release at charge flash/sound) |
| Walking overhead / Horizontal chain | Walking `A` → `A` → `A` → `X+A` → `X+A` |
| Magnetic Double Swipe / Assault | `R+X` / `R+X+A` |
| Magnetic Evasion & Magnetic Shock | `R+Y`, `R+A`, or `R+B`, followed by `X` or `A` |
| Timed Guard & Guard Assault | Hold `R`, press `ZR` before hit (`X` or `X+A` follow-up) |

## Marker, attraction, repulsion, Pin, and Magnetise (either form)

| Move | Input / requirement |
| --- | --- |
| Aim | Hold `ZR` (without `R`), aim with right stick (Glaive cursor) |
| Magnetic Marker shot | `ZR+A` aimed at a large monster |
| Attraction / Repulsion (1 gauge bar) | `ZR+X` (14–40 m) / `ZR+B` (< 14 m); `X` during approach attacks, `B` cancels |
| Magnetic Pin & Finisher (2+ bars) | `R+X`, release `X` while keeping `R` held, press `X+A` in window, then tap `X`/`A` during hold |
| Magnetise | `R+Minus` when current form's Magnetise gauge is full (~80 s boost) |

For Magnet Spike combo-end recovery tables and detailed beta.4–beta.7.5 notes, see
`MOTION_FIXES.md`, `GLAIVE_AIM.md`, and `RELEASE_NOTES.md`.
