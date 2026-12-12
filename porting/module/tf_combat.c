/* W16b: Tonfa combat bring-up adapters & --tonfa-combat-test allowlist.
 * Binding decisions:
 *   D8  - 100% Frontier MV/KO pass-through & faithful sweetspot windows
 *   D15 - mounting == 0 on all Tonfa hits
 *   D52 - GU standard hitstop (no tf_hitstop override; keep HDP hitstop byte)
 *   D53 - exhaust == 0 on all Tonfa hits
 *   Q5  - --tonfa-combat-test allows Ground X/A + Extreme tap 91->98 + Mode Switch
 *   Q6  - ONLY under WP_TF_COMBAT_TEST narrow guard_action() for 8 explicit ground
 *         GP-carrying attacks (14,15,16,44,60,71,74,82) with GP inactive; pure
 *         guard (18) and non-allowlisted GP actions (2,48,52,53) stay blocked.
 * GPL-3.0-or-later. */
#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_combat.h"
#include "tf_common_native.h"
#include "tf_guard_native.h"
#include "tf_mechanics.h"
#include "tf_shapes.h"
#include "tf_hits.h"
#include "tf_gauges.h"
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
#include "tf_ryuki_observe.h"
#endif
#ifdef WP_TF_RYUKI_DELIVERY
#include "tf_kaihou_delivery.h"
#endif
#include "tf_evade.h"
#include "tf_reaction_native.h"
#ifdef WP_TF_COMBAT_TEST
#include "tf_fx_sound.h"
#endif
#ifdef WP_TF_CATALOG
#include "tf_catalog.h"
#endif

#ifdef WP_TF_RYUKI_PRODUCTION
#define TF_COMBAT_LOG(...) ((void)0)
#else
#define TF_COMBAT_LOG(...) logf(__VA_ARGS__)
#endif

struct tf_combat_stats g_tf_combat;

typedef const float *(*tf_joint_mat_t)(void *unit, int32_t joint_id);
typedef void (*tf_add_sharp_t)(void *hunter, int32_t delta, int32_t flag);

static void log_misc_once(unsigned bit, const char *msg, uint32_t a, uint32_t b)
{
 if (bit < 32u && !(g_tf_combat.logged_misc & (1u << bit))) {
  g_tf_combat.logged_misc |= 1u << bit;
  TF_COMBAT_LOG("tonfa-combat: %s a=%u b=%u", msg, a, b);
 }
}

void tf_combat_note_body_pose(void)
{
 if (g_tf_combat.pose_body_native != 0xffffffffu) g_tf_combat.pose_body_native++;
}

void tf_combat_note_pose_fallback(uint32_t action, uint32_t bone)
{
 if (g_tf_combat.pose_fallbacks != 0xffffffffu) g_tf_combat.pose_fallbacks++;
 log_misc_once(0u, "pose-fallback(hand-hts)", action, bone);
}

/* Bound TfMechanicsHost.sample: feed current Tonfa VM state into tf_gauge_tick. */
static int tf_combat_sample(struct tf_state *s, TfGaugeSample *out)
{
 if (!s || !out) return 0;
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 tf_ryuki_observe_clock(s, FIELD(float,s->owner,0x1c));
#endif
 uint16_t mot = 0;
 if (s->enabled && s->group == 1u && s->action < TF_ACTION_COUNT) {
  const TfAction *a = &tf_actions[s->action];
  if (s->sample.step < a->nsteps) mot = tf_steps[a->step0 + s->sample.step].motion;
 }
 out->action = s->enabled ? s->action : 0u;
 out->motion = mot;
 out->group = s->enabled ? (uint8_t)s->group : 0u;
 out->drawn = s->drawn;
 out->air = s->air;
 out->focus = s->skills.focus;
 return 1;
}

/* Bound TfMechanicsHost.arm: validate loaded HDP/HTS bounds, then invoke native
 * MS_ARM (0x2b7240) with flags_idx=3 (0x8007: raw+elem+crit, skip motion-cancel). */
static int tf_combat_arm(struct tf_state *s, unsigned slot, unsigned hit,
                         const TfHitStats *st, const TfEvent *ev)
{
 (void)ev;
#ifdef WP_TF_SMOKE_TEST
 (void)s; (void)slot; (void)hit; (void)st;
 return 0;
#else
 if (!s || !s->owner || slot >= 2u || hit >= 117u || !st) {
  g_tf_combat.arms_rejected++;
  return 0;
 }
 uint8_t *p = s->owner;
 uint8_t *hdp_res = FIELD(uint8_t *, p, 0x3198);
 uint8_t *hts_res = FIELD(uint8_t *, p, 0x319c);
 if (!hdp_res || !hts_res) {
#ifdef WP_TF_COMBAT_TEST
  if (MS_IS_LOCAL(p)) {
#endif
  g_tf_combat.arms_rejected++;
  log_misc_once(1u, "arm-rejected-no-hit-res", s->action, hit);
#ifdef WP_TF_COMBAT_TEST
  }
#endif
  return 0;
 }
 const uint8_t *hdp_buf = FIELD(const uint8_t *, hdp_res, 0x64);
 const uint8_t *hts_buf = FIELD(const uint8_t *, hts_res, 0x64);
 unsigned mode_idx = (s->mode == 2u) ? 2u : 0u;
 unsigned hdp_idx = 1u + hit + (mode_idx == 2u ? 117u : 0u);
 unsigned shape_set = tf_hits[hit].shape * 8u + mode_idx;
 if (!hdp_buf || !hts_buf ||
     hdp_idx >= FIELD(uint32_t, hdp_buf, 8) ||
     shape_set >= FIELD(uint32_t, hts_buf, 8)) {
#ifdef WP_TF_COMBAT_TEST
  if (MS_IS_LOCAL(p)) {
#endif
  g_tf_combat.arms_rejected++;
  log_misc_once(2u, "arm-rejected-oob-hdp-hts", hdp_idx, shape_set);
#ifdef WP_TF_COMBAT_TEST
  }
#endif
  return 0;
 }
 /* C: 0x2b7240(hunter, slot, hdp_idx, 3) -> flags 0x8007 verified for class 5. */
 MS_ARM(p, slot, hdp_idx, 3u);
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 tf_ryuki_observe_arm(s,slot,hit,ev);
#endif
#ifdef WP_TF_COMBAT_TEST
 tf_fx_sound_on_arm(s, hit);
 /* W29 (MP2): remote arm keeps hitboxes & 3D FX, but does not pollute local g_tf_combat. */
 if (!MS_IS_LOCAL(p)) return 1;
#endif
 if (g_tf_combat.arms_total != 0xffffffffu) g_tf_combat.arms_total++;
 if (s->action < TF_ACTION_COUNT) {
  unsigned w = s->action >> 5, b = 1u << (s->action & 31u);
  if (!(g_tf_combat.logged_arms[w] & b)) {
   g_tf_combat.logged_arms[w] |= b;
   TF_COMBAT_LOG("tonfa-combat: arm act=%u hit=%u hdp=%u slot=%u mode=%u mv=%d ko=%d kick=%u sharp=%u",
        s->action, hit, hdp_idx, slot, s->mode, st->mv, st->ko, st->kick, st->sharpness);
  }
 }
 return 1;
#endif
}

/* Bound TfShapePose: weapon shapes (flag & 8) sample live W3r cWeapon joint
 * matrices (w0=hunter+0x23a0 j2/j5, w1=hunter+0x23a4 j2 via vt+0xd0).
 * Body shapes (flag == 0) never reach here (left native in tf_hits_world_c).
 * Note: GU cUnit::getJointMat row-major row-vector layout matches tf_shape_transform's
 * column-major indexing directly (basis X=[0..2], Y=[4..6], Z=[8..10], T=[12..14]). */
static int tf_combat_pose(uint8_t *hunter, unsigned source_bone, unsigned shape_type,
                          uint32_t flags, float world[16], float *uniform_scale)
{
 (void)shape_type;
 if (!hunter || !world || !uniform_scale || !(flags & 8u)) return 0;
 uint8_t *w = (source_bone == 11u) ? FIELD(uint8_t *, hunter, 0x23a4)
                                   : FIELD(uint8_t *, hunter, 0x23a0);
 if (!w) return 0;
 const uint32_t *vt = *(const uint32_t *const *)w;
 if (!vt) return 0;
 tf_joint_mat_t get_joint = (tf_joint_mat_t)(uintptr_t)vt[0xd0u / 4u];
 if (!get_joint) return 0;
 int32_t j = (source_bone == 5u) ? 5 : 2;
 const float *jm = get_joint(w, j);
 if (!jm) return 0;
 for (unsigned i = 0; i < 16u; i++) {
  float v = jm[i];
  if (!(v >= -1e8f && v <= 1e8f)) return 0;
  world[i] = v;
 }
 *uniform_scale = 1.0f;
#ifdef WP_TF_COMBAT_TEST
 if (MS_IS_LOCAL(hunter) && g_tf_combat.pose_weapon_hits != 0xffffffffu) g_tf_combat.pose_weapon_hits++;
#else
 if (g_tf_combat.pose_weapon_hits != 0xffffffffu) g_tf_combat.pose_weapon_hits++;
#endif
 return 1;
}

/* TF_CONTACT (vtable slot 37): called by GU sCollision (0x16b15c) on contact:
 *   kind==0: player/teammate (0x16bef8); kind==1: sEnemy[0..9] (0x16c958, ALL
 *   137 GU monsters: both large uEm and small uEms); kind==3: Palico (0x16cee8);
 *   kind==2/4/5/6: cDamageParam objects/gimmicks (0x16d3c8).
 * Frontier (0x108722f0 + mhfemd.bin +0x32 bit 0) fills Combo/EX on BOTH large
 * and small monsters (GU kind==1) and ignores non-monster targets.
 * Benign non-monster contacts (kind!=1) or native non-Tonfa hits (!s->enabled)
 * are serviced as no-ops (return 1) so they never log spurious callback-28 misses. */
static int tf_combat_contact(struct tf_state *s, unsigned k, unsigned p_arg, const void *data)
{
 (void)k; (void)p_arg;
#ifdef WP_TF_SMOKE_TEST
 (void)s; (void)data;
 return 0;
#else
 if (!s || !s->owner || !data) return 0;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): remote contact never spends sharpness, mutates g_tf_combat, or drives local bounce/gauges. */
 if (!MS_IS_LOCAL(s->owner)) return 1;
#endif
 const uint32_t *v = (const uint32_t *)data;
 uint8_t *atk = (uint8_t *)(uintptr_t)v[0];
 uint8_t *mon = (uint8_t *)(uintptr_t)v[1];
 uint32_t kind = v[2];
 if (kind != 1u) {
  if (g_tf_combat.contacts_non_monster != 0xffffffffu) g_tf_combat.contacts_non_monster++;
  return 1;
 }
 if (!atk || !mon) return 0;
 if (!s->enabled) return 1;
 uint8_t *p = s->owner;
 unsigned slot = (atk == p + 0x3020) ? 0u : (atk == p + 0x30d8) ? 1u : 2u;
 if (slot >= 2u) return 0;
 struct tf_owned *o = &s->owned[slot];
 if (!o->active || o->generation != s->generation || o->hit >= 117u ||
     FIELD(uint8_t *, atk, 0xc) != p || FIELD(uint8_t *, atk, 0x70) != p ||
     FIELD(const uint8_t *, atk, 0x84) != o->resource ||
     FIELD(uint32_t, atk, 0x88) != o->shape) {
  return 0;
 }
 uint16_t stamp = FIELD(uint16_t, atk, 0x34);
 uint32_t mon_u = (uint32_t)(uintptr_t)mon;
 for (unsigned i = 0; i < 4u; i++) {
  const struct tf_contact_seen *c = &s->contact_seen[i];
  if (c->used && c->gen == s->generation && c->slot == slot &&
      c->stamp == stamp && c->mon == mon_u) {
   if (g_tf_combat.contacts_deduped != 0xffffffffu) g_tf_combat.contacts_deduped++;
   return 1;
  }
 }
 struct tf_contact_seen *dst = &s->contact_seen[s->contact_cursor & 3u];
 s->contact_cursor = (uint8_t)((s->contact_cursor + 1u) & 3u);
 dst->gen = s->generation;
 dst->mon = mon_u;
 dst->stamp = stamp;
 dst->slot = (uint8_t)slot;
 dst->used = 1u;

 /* Custom sharpness (>0, e.g. -3 EX / -6 Finisher): donor loss was suppressed
  * via atk+0x30 bit 27; spend source cost exactly once per accepted stamp.
  * Normal weapon hits (sharpness==0, kick==0) use native GU; kicks spend 0. */
 if (!o->kick && o->sharpness > 0u && !o->sharp_spent) {
  o->sharp_spent = 1u;
  FN(tf_add_sharp_t, 0x2ad288)(p, -(int32_t)o->sharpness, 0);
  if (g_tf_combat.custom_sharp_applied != 0xffffffffu) g_tf_combat.custom_sharp_applied++;
 }

 /* W24 S2: Frontier 0x11203ee0/0x11203f60 -> 0x11333fe0 counts Kenbu hits ONLY
  * on large monsters (mon+0xc7a!=0; GU mem.bin 0x50c5c/0x1597ea4: em_id at
  * mon+0xb5f0 has bit 12 clear for all 94 uEm large monsters, set for all 43 uEms
  * small monsters). Bucket 0 = first large monster, bucket 1 = other large monster. */
 unsigned kenbu_target = 2u;
 if (s->charge.active && ((o->hit >= 79u && o->hit <= 90u) || o->hit == 91u || o->hit == 114u)) {
  uint16_t em_id = FIELD(uint16_t, mon, 0xb5f0);
  if (em_id != 0u && em_id != 0xffffu && (em_id & 0x1000u) == 0u) {
   kenbu_target = tf_kenbu_bucket(&s->charge, mon_u);
   if (o->hit >= 79u && o->hit <= 90u && kenbu_target < 2u) {
    if (g_tf_combat.kenbu_hits_large != 0xffffffffu) g_tf_combat.kenbu_hits_large++;
   }
  } else if (o->hit >= 79u && o->hit <= 90u) {
   if (g_tf_combat.kenbu_hits_small != 0xffffffffu) g_tf_combat.kenbu_hits_small++;
  }
 }
 /* Neutral average hitzone ratio (1,1,1,0 => 48 Short / 40 Long) until W8
  * monster-part hitzone query is bound. No hitstop modification (Decision 52). */
#ifdef WP_TF_RYUKI_DELIVERY
 if ((o->hit == 91u || o->hit == 114u) && kenbu_target < 2u)
  tf_kaihou_delivery_note_contact(s, mon_u, (uint32_t)(uintptr_t)atk, o->hit, kenbu_target);
#endif
 tf_mechanics_hit(s, o->hit, 1u, 1u, 1u, 0u, kenbu_target);
 /* W23 S4b: Frontier 0x1133b420 checks mhfemd.bin +0x32 bit 1 (0x03 on 158/158
  * large+small monsters, 0x00 only on 19 NPCs/props), matching GU kind==1 (sEnemy).
  * Non-monster kind!=1 returns above and never bounces. */
 if (tf_physics_contact(s, s->generation, 1u) && s->group == 1u && tf_air_action(s->action)) {
  if (g_tf_combat.air_contacts_bounceable != 0xffffffffu) g_tf_combat.air_contacts_bounceable++;
 }
 if (g_tf_combat.contacts_accepted != 0xffffffffu) g_tf_combat.contacts_accepted++;
#ifndef WP_TF_RYUKI_PRODUCTION
 if (g_tf_combat.logged_contacts < 64u) {
  g_tf_combat.logged_contacts++;
  TF_COMBAT_LOG("tonfa-combat: contact act=%u hit=%u slot=%u stamp=%u mon=%x mv=%u ko=%u mode=%u kick=%u sharp=%u hs=%u mount=%u ex=%d combo=%d",
       s->action, o->hit, slot, stamp, mon_u,
       (unsigned)FIELD(uint16_t, atk, 0x9c), (unsigned)FIELD(uint8_t, atk, 0x56),
       s->mode, o->kick, o->sharpness, (unsigned)FIELD(uint8_t, atk, 0x6c),
       (unsigned)FIELD(uint8_t, atk, 0x9f), s->gauges.ex, s->gauges.combo);
 }
#endif
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 if (tf_hits[o->hit].finisher) {
  tf_ryuki_observe_finisher_contact(s, slot, o->hit, mon_u,
      (uint32_t)(uintptr_t)atk, stamp);
 }
#endif
 return 1;
#endif
}

/* W20 S3b: GU super-armor adapter (host.armor).
 * C: mem.bin 0x30315c (kind 1) sets max(cur, frames) on *(float*)(p+0x2b34); 0x29e6c0
 * ticks +0x2b34 down via 0x53aa84; 0x29f6d0..0x29f714 maps +0x2b34 > 0 to bit 0x2000 of
 * *(uint32_t*)(p+0x2844); VT_GS[335] (0x2b266c) -> VT_GS[108] (0x269338) -> 0x2f24ec
 * suppresses small flinch (r5 < 2) while keeping damage & heavy knockback (r5 >= 2).
 * Never clobbers native timers: tracks armor_written; clears +0x2b34 & 0x2000 ONLY when
 * 0 < cur <= armor_written; if native raised (> armor_written) or reset (<= 0, e.g.
 * 0x299764/0x3023fc), releases ownership without writing. */
static int tf_combat_armor(struct tf_state *s, float source_ticks)
{
#ifdef WP_TF_SMOKE_TEST
 (void)s; (void)source_ticks;
 return 0;
#else
 if (!s || !s->owner) return 0;
 uint8_t *p = s->owner;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): GU netPlAction/netPlCondition replicates remote +0x2844; never write remote +0x2b34 or g_tf_combat. */
 if (!MS_IS_LOCAL(p)) return 1;
#endif
 float cur = FIELD(float, p, 0x2b34);
 if (source_ticks > 0.0f && s->enabled) {
  float want = 2.0f * source_ticks;
  if (s->physics.armor_owned) {
   if (cur > s->physics.armor_written) {
    s->physics.armor_owned = 0u;
    s->physics.armor_written = 0.0f;
    return 1;
   }
   if (!(cur > 0.0f)) {
    s->physics.armor_owned = 0u;
    s->physics.armor_written = 0.0f;
    s->armor = 0.0f;
    return 1;
   }
  } else if (cur > want) {
   return 1;
  }
  FIELD(float, p, 0x2b34) = want;
  FIELD(uint32_t, p, 0x2844) |= 0x2000u;
  s->physics.armor_owned = 1u;
  s->physics.armor_written = want;
  if (g_tf_combat.armor_sets != 0xffffffffu) g_tf_combat.armor_sets++;
 } else if (s->physics.armor_owned) {
  if (cur > 0.0f && cur <= s->physics.armor_written) {
   FIELD(float, p, 0x2b34) = 0.0f;
   FIELD(uint32_t, p, 0x2844) &= ~0x2000u;
   if (g_tf_combat.armor_clears != 0xffffffffu) g_tf_combat.armor_clears++;
  }
  s->physics.armor_owned = 0u;
  s->physics.armor_written = 0.0f;
 }
 return 1;
#endif
}

/* W20 S3b: GU stamina regeneration pause adapter (host.regen_pause).
 * C: mem.bin 0x2a2fc4 writes *(float*)(p+0x276c) for local player; uPlayer::update
 * (0x29dbe0..0x29dc10) ticks +0x276c down via 0x53aa84 and skips stamina regeneration
 * (0x29dd40 -> 0x2a3e50) while +0x276c > 0. Tracks regen_written and never clobbers a
 * longer or reset native pause on refresh or Dash exit. */
typedef void (*tf_regen_pause_t)(void *hunter, float frames);
static int tf_combat_regen_pause(struct tf_state *s)
{
#ifdef WP_TF_SMOKE_TEST
 (void)s;
 return 0;
#else
 if (!s || !s->owner) return 0;
 uint8_t *p = s->owner;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): stamina regen pause (+0x276c) is local-only. */
 if (!MS_IS_LOCAL(p)) return 1;
#endif
 float cur = FIELD(float, p, 0x276c);
 const float want = 4.0f;
 if (s->physics.regen_owned) {
  if (!(cur > 0.0f && cur <= s->physics.regen_written)) {
   s->physics.regen_owned = 0u;
   s->physics.regen_written = 0.0f;
   return 1;
  }
 } else if (cur > want) {
  return 1;
 }
 FN(tf_regen_pause_t, 0x2a2fc4)(p, want);
 float after = FIELD(float, p, 0x276c);
 if (after > 0.0f) {
  s->physics.regen_owned = 1u;
  s->physics.regen_written = after;
 } else {
  s->physics.regen_owned = 0u;
  s->physics.regen_written = 0.0f;
 }
 if (g_tf_combat.regen_pauses != 0xffffffffu) g_tf_combat.regen_pauses++;
 return 1;
#endif
}

/* W21 S4a: Native GU environment probes (TfPhysicsHost.{sample, move, wall}).
 * C: mem.bin 0x2e8c24(hunter, &floor_y) -> non-mutating floor probe (cache fast-path
 * at +0x2ed0/+0x2ea0 -> +0x10f0, live stage raycast 0x18192c on *(void**)MAIN(0x021270e0)).
 * C: mem.bin 0x182374(sStageColl, hunter, area, new_pos, old_pos, mask1, mask2, radius)
 * -> pure sphere sweep (radius *(float*)MAIN(0x01628448)=48.0, height_off *(float*)MAIN(0x0162844c)=60.0,
 * mask1=vt[43](p,2)|(move_state==2?0x400:0) @ 0x2e8ddc, mask2=vt[42](p) @ 0x2e8db4). */
typedef int (*tf_floor_probe_t)(void *hunter, float *out_floor_y);
typedef uint32_t (*tf_coll_mask2_t)(void *hunter);
typedef uint32_t (*tf_coll_mask1_t)(void *hunter, uint32_t arg);
typedef int (*tf_stage_sweep_t)(void *stage_coll, void *hunter, uint32_t area,
                                float *new_pos, const float *old_pos,
                                uint32_t mask1, uint32_t mask2, float radius);

static int tf_finite_coord(float v) { return v >= -10000000.0f && v <= 10000000.0f; }

static int tf_env_sample(struct tf_state *s, TfEnvironment *out)
{
#ifdef WP_TF_SMOKE_TEST
 (void)s; (void)out;
 return 0;
#else
 if (!s || !s->owner || !out) return 0;
 uint8_t *p = s->owner;
 void *stage_coll = *(void **)MAIN(0x021270e0);
 if (!stage_coll) {
  if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
  return 0;
 }
 float x = FIELD(float, p, 0x40), y = FIELD(float, p, 0x44), z = FIELD(float, p, 0x48);
 if (!tf_finite_coord(x) || !tf_finite_coord(y) || !tf_finite_coord(z)) {
  if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
  return 0;
 }
 float floor_y = y;
 int ok = FN(tf_floor_probe_t, 0x2e8c24)(p, &floor_y);
 if (ok != 1 || !tf_finite_coord(floor_y)) {
  if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
  return 0;
 }
 float tol = (FIELD(uint8_t, p, 0x2505) == 2u) ? 0.5f : 5.0f;
 out->position[0] = x;
 out->position[1] = y;
 out->position[2] = z;
 out->floor = floor_y;
 out->grounded = (y <= floor_y + tol) ? 1u : 0u;
 /* Climbable-wall mid-air latch (Frontier 0x11338798 -> action 0x1b) is gated in S4a;
  * solid wall/cliff collision is enforced in tf_env_move via 0x182374. */
 out->wall_takeoff = 0u;
 out->bounceable = 0u;
 out->valid = TF_ENV_ALL;
 out->generation = s->generation;
 out->owner = p;
 if (g_tf_combat.env_samples != 0xffffffffu) g_tf_combat.env_samples++;
 return 1;
#endif
}

static int tf_env_move(struct tf_state *s, const float local[3])
{
#ifdef WP_TF_SMOKE_TEST
 (void)s; (void)local;
 return 0;
#else
 if (!s || !s->owner || !local) return 0;
 for (unsigned i = 0; i < 3u; i++) {
  if (!(local[i] >= -10000.0f && local[i] <= 10000.0f)) {
   if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
   return 0;
  }
 }
 uint8_t *p = s->owner;
 void *stage_coll = *(void **)MAIN(0x021270e0);
 if (!stage_coll) {
  if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
  return 0;
 }
 float old_x = FIELD(float, p, 0x40), old_y = FIELD(float, p, 0x44), old_z = FIELD(float, p, 0x48);
 if (!tf_finite_coord(old_x) || !tf_finite_coord(old_y) || !tf_finite_coord(old_z)) {
  if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
  return 0;
 }
 float yaw = FIELD(uint16_t, p, 0xfec) * MS_U16_RAD;
 float c = cosf_gu(yaw), sn = sinf_gu(yaw);
 float dx = c * local[0] + sn * local[2];
 float dy = local[1];
 float dz = c * local[2] - sn * local[0];
 float cand_x = old_x + dx, cand_y = old_y + dy, cand_z = old_z + dz;
 if (!tf_finite_coord(cand_x) || !tf_finite_coord(cand_y) || !tf_finite_coord(cand_z)) {
  if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
  return 0;
 }
 unsigned airborne = FIELD(uint8_t, p, 0x2505) == 2u;
 if (dx != 0.0f || dy != 0.0f || dz != 0.0f) {
  const uint32_t *vt = *(const uint32_t *const *)p;
  if (!vt || !vt[42] || !vt[43]) {
   if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
   return 0;
  }
  float height_off = *(const float *)MAIN(0x0162844c);
  float radius = *(const float *)MAIN(0x01628448);
  if (!(height_off > 0.0f && height_off <= 1000.0f)) height_off = 60.0f;
  if (!(radius > 0.0f && radius <= 1000.0f)) radius = 48.0f;
  uint32_t area = FIELD(uint8_t, p, 0x1054);
  uint32_t mask1 = ((tf_coll_mask1_t)(uintptr_t)vt[43])(p, 2u) | (airborne ? 0x400u : 0u);
  uint32_t mask2 = ((tf_coll_mask2_t)(uintptr_t)vt[42])(p);
  float old_s[4] = { old_x, old_y + height_off, old_z, 0.0f };
  float new_s[4] = { cand_x, cand_y + height_off, cand_z, 0.0f };
  int hit = FN(tf_stage_sweep_t, 0x182374)(stage_coll, p, area, new_s, old_s, mask1, mask2, radius);
  if (hit == 1) {
   if (!tf_finite_coord(new_s[0]) || !tf_finite_coord(new_s[1]) || !tf_finite_coord(new_s[2])) {
    if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
    return 0;
   }
   cand_x = new_s[0];
   cand_z = new_s[2];
   if (airborne) cand_y = new_s[1] - height_off;
   if (g_tf_combat.env_wall_hits != 0xffffffffu) g_tf_combat.env_wall_hits++;
  }
 }
 FIELD(float, p, 0x40) = cand_x;
 FIELD(float, p, 0x44) = cand_y;
 FIELD(float, p, 0x48) = cand_z;
 float post_floor = cand_y;
 if (FN(tf_floor_probe_t, 0x2e8c24)(p, &post_floor) != 1 || !tf_finite_coord(post_floor)) {
  FIELD(float, p, 0x40) = old_x;
  FIELD(float, p, 0x44) = old_y;
  FIELD(float, p, 0x48) = old_z;
  if (g_tf_combat.env_invalid != 0xffffffffu) g_tf_combat.env_invalid++;
  return 0;
 }
 if (cand_y < post_floor) {
  FIELD(float, p, 0x44) = post_floor;
  if (g_tf_combat.env_floor_clamps != 0xffffffffu) g_tf_combat.env_floor_clamps++;
 }
 if (g_tf_combat.env_moves != 0xffffffffu) g_tf_combat.env_moves++;
 return 1;
#endif
}

static int tf_env_wall(struct tf_state *s)
{
#ifdef WP_TF_SMOKE_TEST
 (void)s;
 return 0;
#else
 if (!s) return 0;
 if (g_tf_combat.env_wall_gated != 0xffffffffu) g_tf_combat.env_wall_gated++;
 log_misc_once(4u, "gated-wall-takeoff", s->group, s->action);
 tf_physics_safe_abort(s);
 return 1;
#endif
}

/* D99: read the equipped Tonfa's own post-rarity base raw (no charms, no buffs). */
static unsigned tf_weapon_base_raw(const struct tf_state *s)
{
 if (!s || !s->owner) return 0u;
 const uint8_t *info = FIELD(const uint8_t *, s->owner, 0x13c4);
 if (!info) return 0u;
#ifdef WP_TF_CATALOG
 /* FIX2 (Bug 6): cPlayerInfo holds 7 equipment records (k=0..6, stride 0x2c). */
 for (unsigned k = 0; k < 7u; k++) {
  unsigned packed = FIELD(uint16_t, info, 0x1cu + 0x2cu * k);
  if ((packed & 31u) == WP_TONFA_FINAL_TYPE) {
   const uint8_t *base = 0, *level = 0;
   if (tf_catalog_rows(FIELD(uint16_t, info, 0x1eu + 0x2cu * k), (packed >> 5) & 31u, &base, &level) && level)
    return FIELD(uint16_t, level, 12);
   break;
  }
 }
#endif
 int raw = FIELD(int16_t, info, 0x320);
 return raw > 0 ? (unsigned)raw : 0u;
}

#ifdef WP_TF_RYUKI_DELIVERY
static int tf_combat_kaihou(struct tf_state *s, unsigned tier_tag)
{
#ifdef WP_TF_COMBAT_TEST
 tf_fx_sound_on_kaihou(s, tier_tag);
 if (s && s->owner && !MS_IS_LOCAL(s->owner)) return 0;
#endif
 unsigned target_hp = tf_kenbu_kaihou_hp(tier_tag, tf_weapon_base_raw(s));
 return tf_kaihou_delivery_schedule(s, target_hp) ? 1 : 0;
}
#else
/* W24 S2: Kaihou fixed explosion stays gated outside delivery builds. */
static int tf_combat_kaihou(struct tf_state *s, unsigned tier_tag)
{
#ifdef WP_TF_COMBAT_TEST
 tf_fx_sound_on_kaihou(s, tier_tag);
 if (s && s->owner && !MS_IS_LOCAL(s->owner)) return 0;
#endif
 unsigned target_hp = tf_kenbu_kaihou_hp(tier_tag, tf_weapon_base_raw(s));
 if (g_tf_combat.kaihou_booms_gated != 0xffffffffu) g_tf_combat.kaihou_booms_gated++;
 g_tf_combat.kaihou_last_boom_mv = target_hp;
 log_misc_once(5u, "kaihou-boom-gated", target_hp, g_tf_combat.kaihou_booms_gated);
 return 0;
}
#endif

/* W26 S3c: Observer-only midpoint at 0x16b3c8 (sCollision::update player loop,
 * right before slot 44 invuln check). Verifies active Tonfa dodge i-frames,
 * Frontier evade-action table (mhfdat[0x8c0][+0x58]), damaging monster attack
 * (mem.bin 0x176154..0x176188), deduplication per (owner, atk, stamp), and real
 * geometric overlap via GU's pure collision helpers 0x168198/0x167b5c/0x1683dc,
 * then calls tf_physics_evaded with monotonic serial and EX-evade flag.
 * Non-Tonfa hunters return immediately with zero side effects. */
typedef const uint8_t *(*tf_hts_set_t)(const void *hts, uint32_t set_idx);
typedef int (*tf_geom_test_t)(const float *shape, const float *hcap, float *out_pos);

struct tf_evade_seen_entry {
 uint32_t owner, atk, gen;
 uint16_t stamp;
 uint8_t used;
};
static struct tf_evade_seen_entry s_evade_seen[8];
static uint8_t s_evade_cursor;
static uint32_t s_evade_serial;

void tf_evade_contact_c(uint32_t *r, const uint32_t *orig_sp)
{
#ifdef WP_TF_SMOKE_TEST
 (void)r; (void)orig_sp;
 return;
#else
 if (!r || !orig_sp) return;
 uint8_t *hunter = (uint8_t *)(uintptr_t)r[7];
 const uint8_t *atk = (const uint8_t *)(uintptr_t)r[5];
 const uint8_t *col = (const uint8_t *)(uintptr_t)orig_sp[2];
 if (!hunter || !atk || !col) return;
 struct tf_state *s = wp_tf_find(hunter);
 if (!s || !s->enabled) return;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): evade-contact reward & counters are local-only. */
 if (!MS_IS_LOCAL(hunter)) return;
#endif
 if (g_tf_combat.evade_obs_calls != 0xffffffffu) g_tf_combat.evade_obs_calls++;
 /* Frontier 0x1137ef10: requires active dodge i-frames (player+0x4ee > 0 -> GU +0x2b40 > 0). */
 if (!(FIELD(float, hunter, 0x2b40) > 0.0f)) return;
 if (!tf_evade_fill_action(s->group, s->action)) return;
 /* GU 0x176154..0x176188: damaging monster attack filter (kind 1 & group 2/8 & power > 0). */
 uint8_t grp_k = FIELD(uint8_t, atk, 0x6d);
 if (grp_k != 2u && grp_k != 8u) return;
 if (FIELD(uint8_t, atk, 0x10) != 1u && FIELD(uint8_t, atk, 0x6e) != 1u) return;
 int16_t raw_pwr = FIELD(int16_t, atk, 0x38);
 if (raw_pwr <= 0) return;

 uint32_t owner_u = (uint32_t)(uintptr_t)hunter;
 uint32_t atk_u = (uint32_t)(uintptr_t)atk;
 uint16_t stamp = FIELD(uint16_t, atk, 0x34);
 for (unsigned i = 0; i < 8u; i++) {
  const struct tf_evade_seen_entry *e = &s_evade_seen[i];
  if (e->used && e->owner == owner_u && e->atk == atk_u && e->stamp == stamp && e->gen <= s->generation) {
   if (g_tf_combat.evade_deduped != 0xffffffffu) g_tf_combat.evade_deduped++;
   return;
  }
 }

 /* GU 0x16bb88..0x16bde8: exact hurtbox capsule & attack shape-set overlap test. */
 uint32_t hidx = FIELD(uint32_t, hunter, 0x3260);
 if (hidx > 0xffu) return;
 const uint8_t *he = col + hidx * 32u;
 if (FIELD(uint8_t, he, 0x1c) != 2u) return;
 float hcap[9] = {
  FIELD(float, he, 0x24), FIELD(float, he, 0x28), FIELD(float, he, 0x2c), 0.0f,
  FIELD(float, he, 0x30), FIELD(float, he, 0x34), FIELD(float, he, 0x38), 0.0f,
  FIELD(float, he, 0x20)
 };
 const uint8_t *hts = FIELD(const uint8_t *, atk, 0x84);
 if (!hts) return;
 const uint32_t *hts_vt = *(const uint32_t *const *)hts;
 if (!hts_vt || !hts_vt[0x44u / 4u]) return;
 const uint8_t *set = ((tf_hts_set_t)(uintptr_t)hts_vt[0x44u / 4u])(hts, FIELD(uint32_t, atk, 0x88));
 if (!set) return;
 uint32_t n = FIELD(uint32_t, set, 4);
 const uint32_t *ptrs = FIELD(const uint32_t *, set, 8);
 if (!n || n > 64u || !ptrs) return;
 uint32_t base_idx = FIELD(uint32_t, atk, 0x1c);
 unsigned overlap = 0u;
 for (uint32_t sb = 0u; sb < n; sb++) {
  if (!ptrs[sb]) continue;
  uint32_t aidx = base_idx + sb;
  if (aidx > 0x3fu) continue;
  const uint8_t *ae = col + aidx * 32u + 0x2030u;
  uint8_t stype = FIELD(uint8_t, ae, 0);
  float hit_pos[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
  int hit = 0;
  if (stype == 1u) {
   float sph[4] = { FIELD(float, ae, 8), FIELD(float, ae, 12), FIELD(float, ae, 16), FIELD(float, ae, 4) };
   hit = FN(tf_geom_test_t, 0x168198)(sph, hcap, hit_pos);
  } else if (stype == 3u) {
   float cap[9] = {
    FIELD(float, ae, 8), FIELD(float, ae, 12), FIELD(float, ae, 16), 0.0f,
    FIELD(float, ae, 20), FIELD(float, ae, 24), FIELD(float, ae, 28), 0.0f,
    FIELD(float, ae, 4)
   };
   hit = FN(tf_geom_test_t, 0x1683dc)(cap, hcap, hit_pos);
  } else if (stype == 2u) {
   float obb[9] = {
    FIELD(float, ae, 8), FIELD(float, ae, 12), FIELD(float, ae, 16), 0.0f,
    FIELD(float, ae, 20), FIELD(float, ae, 24), FIELD(float, ae, 28), 0.0f,
    FIELD(float, ae, 4)
   };
   hit = FN(tf_geom_test_t, 0x167b5c)(obb, hcap, hit_pos);
  }
  if (hit) { overlap = 1u; break; }
 }
 if (!overlap) return;
 if (g_tf_combat.evade_geom_hits != 0xffffffffu) g_tf_combat.evade_geom_hits++;

 struct tf_evade_seen_entry *dst = &s_evade_seen[s_evade_cursor & 7u];
 s_evade_cursor = (uint8_t)((s_evade_cursor + 1u) & 7u);
 dst->owner = owner_u;
 dst->atk = atk_u;
 dst->gen = s->generation;
 dst->stamp = stamp;
 dst->used = 1u;

 unsigned ex_success = (s->group == 1u && tf_evade_ex_action(s->action)) ? 1u : 0u;
 uint32_t serial = ++s_evade_serial;
 if (serial == 0u) serial = ++s_evade_serial;
 if (tf_physics_evaded(s, s->generation, serial, (unsigned)raw_pwr, ex_success)) {
  if (g_tf_combat.evade_rewarded != 0xffffffffu) g_tf_combat.evade_rewarded++;
  if (ex_success && g_tf_combat.evade_ex_buffs != 0xffffffffu) g_tf_combat.evade_ex_buffs++;
  if (g_tf_combat.evade_rewarded <= 24u) {
   TF_COMBAT_LOG("tonfa-combat: evade-contact g=%u act=%u pwr=%d ex=%u serial=%u ex_after=%d buff=%d",
        s->group, s->action, (int)raw_pwr, ex_success, serial, s->gauges.ex, (int)s->gauges.buff);
  }
 }
#endif
}

/* W26 S7: Statically proved GU group 0x40 airborne knockback/launch families
 * (mem.bin 0x2b99d4/0x2ba82c/0x2bb164 + tab1 0x16289f4 -> Frontier 0x10a00170/0x113331d0).
 * Ground-impact slides (0x3ee/0x3f1/0x3f7), trip (act 2/3), target 29, and target 25
 * (no Frontier producer) stay gated pending W6 §G obs #5 live observation. */
static const struct tf_reaction_family s_ukemi_families[10] = {
 { 0x40u, 4u, 0x3edu, 0xd5u, 27u, 0u },
 { 0x40u, 4u, 0x3f6u, 0xd6u, 27u, 0u },
 { 0x40u, 5u, 0x3f0u, 0xd0u, 27u, 0u },
 { 0x40u, 5u, 0x3fcu, 0xd6u, 27u, 0u },
 { 0x40u, 6u, 0x3f5u, 0xcdu, 26u, 0u },
 { 0x40u, 6u, 0x3f6u, 0xd6u, 26u, 0u },
 { 0x40u, 7u, 0x3fbu, 0xcdu, 26u, 0u },
 { 0x40u, 7u, 0x3fcu, 0xd6u, 26u, 0u },
 { 0x40u, 8u, 0x3edu, 0xd5u, 27u, 0u },
 { 0x40u, 8u, 0x3f6u, 0xd6u, 27u, 0u },
};

void tf_combat_ukemi_tick(struct tf_state *s)
{
#ifdef WP_TF_SMOKE_TEST
 (void)s;
 return;
#else
 if (!s || !s->owner || s->enabled) return;
 uint8_t *p = s->owner;
 if (!MS_IS_LOCAL(p) || !ms_drawn(p) || FIELD(uint16_t, p, 0x2506) != 0x40u) return;
 if (!(FIELD(uint16_t, p, 0x13f8) & 0x80u)) return;
 TfEnvironment env;
 if (!tf_physics_environment(s, &env)) {
  if (g_tf_combat.ukemi_rejected != 0xffffffffu) g_tf_combat.ukemi_rejected++;
  return;
 }
 struct tf_native_reaction_observation obs = {0};
 obs.gu_group = 0x40u;
 obs.gu_action = FIELD(uint16_t, p, 0x250a);
 obs.gu_motion = (uint16_t)CUR_MOTION(p);
 obs.drawn = 1u;
 obs.motion_loaded = 1u;
 obs.blending = (FIELD(float, p, 0x4f4) > 0.0f) ? 1u : 0u;
 obs.input_eligible = (FIELD(int16_t, p, 0x13d6) > 0) ? 1u : 0u;
 obs.step_pressed = 1u;
 obs.frame = MS_FRAME(p) * 0.5f;
 obs.height = env.position[1];
 obs.floor = env.floor;
 int target = tf_native_reaction_target(s, &obs);
 if (target != 26 && target != 27) {
  if (g_tf_combat.ukemi_rejected != 0xffffffffu) g_tf_combat.ukemi_rejected++;
  return;
 }
 float floor_xyz[3] = { env.position[0], env.floor, env.position[2] };
 tf_air_ground(&s->physics.air, floor_xyz);
 if (!tf_start(s, (unsigned)target)) {
  if (g_tf_combat.ukemi_rejected != 0xffffffffu) g_tf_combat.ukemi_rejected++;
  return;
 }
 FIELD(float, p, 0x1010) = 0.0f;
 FIELD(float, p, 0x1014) = 0.0f;
 FIELD(float, p, 0x1018) = 0.0f;
 FIELD(uint8_t, p, 0x274a) &= (uint8_t)~1u;
 if (target == 27) FIELD(float, p, 0x44) = env.floor;
 else { s->air_lifted = 1u; s->launch_pending = 0u; }
 s->source_remainder = 0.0f;
 s->logical_pending = 0u;
 if (g_tf_combat.ukemi_started != 0xffffffffu) g_tf_combat.ukemi_started++;
 if (g_tf_combat.ukemi_started <= 24u) {
  TF_COMBAT_LOG("tonfa-combat: ukemi target=%d g40_act=%u mot=%x y=%d floor=%d",
       target, (unsigned)obs.gu_action, (unsigned)obs.gu_motion, (int)obs.height, (int)obs.floor);
 }
#endif
}

void tf_combat_init(void)
{
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 tf_ryuki_observe_init();
#endif
#ifndef WP_TF_SMOKE_TEST
 static const TfMechanicsHost mech_host = { tf_combat_sample, tf_combat_arm, tf_combat_kaihou };
 static const TfPhysicsHost phys_host = { tf_env_sample, tf_env_move, tf_env_wall, tf_combat_armor, tf_combat_regen_pause, 0 };
 tf_mechanics_bind(&mech_host);
 tf_physics_bind(&phys_host);
 tf_shapes_bind(tf_combat_pose);
 tf_register(TF_CONTACT, tf_combat_contact);
 tf_bind_reaction_families(s_ukemi_families, (unsigned)(sizeof(s_ukemi_families) / sizeof(s_ukemi_families[0])));
#ifdef WP_TF_COMBAT_TEST
 tf_fx_sound_init();
#endif
#endif
}

#ifdef WP_TF_COMBAT_TEST
int tf_combat_root_allowed(unsigned root_idx)
{
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 if(root_idx==5u)return 1;
#endif
 if(root_idx==9u)return tf_guard_available();
 /* W24+W22c: roots[11] = {0:R+X+A(Kenbu), 1:R+Y(EX), 2:R+X(Long), 3:R+A(Short),
  *  4:R+B(Jump), 5:X+A(Ryuki-GATED), 6:X(Basic1), 7:A(Special1), 8:B(Step),
  *  9:R(Guard, readiness-gated), 10:Dash} */
 return root_idx == 0u || root_idx == 1u || root_idx == 2u || root_idx == 3u ||
        root_idx == 4u || root_idx == 6u || root_idx == 7u || root_idx == 8u ||
        root_idx == 10u;
}

int tf_combat_common_allowed(unsigned action)
{
 /* W21 S4a: group-0 Steps (107..110, 126..129), Unsheathed Dash (200..202), Drawn Fall (9). */
 return action == 9u ||
        (action >= 107u && action <= 110u) ||
        (action >= 126u && action <= 129u) ||
        (action >= 200u && action <= 202u);
}

int tf_combat_action_allowed(unsigned action)
{
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 if(action==5u||action==9u||action==13u||action==62u||action==66u||action==86u)return 1;
#endif
 /* W26+W22c: W24 (117) + proved Ukemi (26, 27) + Guard (18 when ready) = 120 actions.
  * Finisher (5, 9, 13, 62, 66, 86) and unproved Ukemi (25, 29) stay blocked. */
 if(action==18u)return tf_guard_available();
 switch (action) {
 /* W26 S7: proved airborne knockback/launch Ukemi (26 mid-air, 27 low ground-clamp) */
 case 26u: case 27u:
 /* W24 S2: Sengoku Kenbu entry (57,137,138), Extreme loop (125) & legacy (118..124,126), Kaihou (58) */
 case 57u: case 58u: case 137u: case 138u:
 case 118u: case 119u: case 120u: case 121u: case 122u:
 case 123u: case 124u: case 125u: case 126u:
 /* W21 S4a: Moving Draw, Jump Evade, Fast Landing */
 case 0u: case 11u: case 12u: case 23u: case 37u:
 /* W23 S4b: Air Combo (52, 53 GP inactive), Spin Drop, Glide Kick, Bounce, Landings */
 case 32u: case 34u: case 38u:
 case 52u: case 53u: case 54u: case 55u: case 56u:
 /* W23 S4b: Air Step 1/2, Air Mode Switch, Air Pile Evade, Air EX Evade */
 case 40u: case 41u: case 42u: case 43u:
 case 114u: case 115u: case 116u: case 117u:
 case 143u: case 144u:
 case 145u: case 146u: case 147u: case 148u:
 case 149u: case 150u: case 151u: case 152u:
 /* Core ground X/A chains */
 case 14u: case 15u: case 16u: case 17u:
 case 19u: case 20u: case 21u: case 22u:
 case 24u: case 28u: case 44u: case 45u:
 case 60u: case 61u: case 65u: case 68u:
 case 69u: case 70u: case 71u: case 73u: case 74u:
 /* Extreme X->X tap-charge wrapper & release follow-ups */
 case 91u: case 92u: case 93u: case 98u: case 82u: case 83u:
 /* Charges & EX Charge Releases (W18 S0) */
 case 46u: case 47u: case 50u: case 51u: case 59u:
 case 87u: case 88u: case 89u: case 90u:
 case 127u: case 128u: case 129u:
 /* Mode Switch Short <-> Long */
 case 35u: case 39u: case 63u: case 67u:
 case 76u: case 78u: case 79u: case 81u:
 /* W19 S1: 2nd-side evades & post-step attacks (48 GP inactive) */
 case 6u: case 7u:
 case 100u: case 101u: case 102u: case 103u:
 case 104u: case 105u: case 106u: case 107u:
 case 108u: case 109u: case 110u: case 111u:
 case 48u: case 49u: case 140u:
 /* W19 S3a: Ground EX Evades */
 case 75u: case 77u: case 80u: case 84u: case 85u: case 136u:
 /* W20 S3b: Unsheathed Dash attacks (2 GP inactive) */
 case 1u: case 2u: case 3u:
  return 1;
 default:
  return 0;
 }
}

int tf_combat_dispatch_allowed(unsigned tag)
{
 if (tag < TF_ACTION_COUNT) return tf_combat_action_allowed(tag);
 /* W23 S4b: all 10 virtual tags 153..162 (Step, Jump, Air Step 1/2, Air Pile,
  * Dash, Ground EX, 2nd-side L/R, Air EX). */
 return tag >= 153u && tag <= 162u;
}

int tf_combat_gu_action_allowed(unsigned gu_action)
{
 if (gu_action < TF_ACTION_COUNT) return tf_combat_action_allowed(gu_action);
 if (gu_action >= 153u && gu_action <= 162u) return 1;
 int common = tf_common_source_action(gu_action);
 return common >= 0 && tf_combat_common_allowed((unsigned)common);
}

void tf_combat_log_step(unsigned action, float stamina, float iframe)
{
 if (g_tf_combat.steps_started != 0xffffffffu) g_tf_combat.steps_started++;
 if (g_tf_combat.steps_started <= 24u) {
  TF_COMBAT_LOG("tonfa-combat: step act=%u stam=%d if=%d", action, (int)stamina, (int)iframe);
 }
}

void tf_combat_log_ex_spend(unsigned action, int ex_after)
{
 if (g_tf_combat.ex_evades_spent != 0xffffffffu) g_tf_combat.ex_evades_spent++;
 if (g_tf_combat.ex_evades_spent <= 24u) {
  TF_COMBAT_LOG("tonfa-combat: ex-spend act=%u ex=%d", action, ex_after);
 }
}

void tf_combat_log_dash(unsigned action, float stamina)
{
 if (g_tf_combat.dashes_started != 0xffffffffu) g_tf_combat.dashes_started++;
 if (g_tf_combat.dashes_started <= 24u) {
  TF_COMBAT_LOG("tonfa-combat: dash act=%u stam=%d", action, (int)stamina);
 }
}

void tf_combat_log_gated_root(unsigned root_idx, uint32_t logical)
{
 if (root_idx < 11u) {
  if (g_tf_combat.root_gated[root_idx] != 0xffffffffu) g_tf_combat.root_gated[root_idx]++;
  if (!(g_tf_combat.logged_roots & (1u << root_idx))) {
   g_tf_combat.logged_roots |= 1u << root_idx;
   TF_COMBAT_LOG("tonfa-combat: gated root %u (logical=%x)", root_idx, logical);
  }
 }
}

void tf_combat_log_gated_action(unsigned action)
{
 if (g_tf_combat.action_gated != 0xffffffffu) g_tf_combat.action_gated++;
 if (action < TF_ACTION_COUNT) {
  unsigned w = action >> 5, b = 1u << (action & 31u);
  if (!(g_tf_combat.logged_actions[w] & b)) {
   g_tf_combat.logged_actions[w] |= b;
   TF_COMBAT_LOG("tonfa-combat: gated action 0x10/%u -> neutral (total=%u)", action, g_tf_combat.action_gated);
  }
 } else {
  log_misc_once(3u, "gated-action-high", action, g_tf_combat.action_gated);
 }
}

void tf_combat_indirect_gate(unsigned k, uint16_t row[3])
{
 if (row[0] != 0x10u) return;
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 if(k==3u&&row[1]==5u)return;
#endif
 if(row[1]==18u && tf_guard_available() && (k==2u||k==3u||k==4u))return;
 /* W23 S4b: allow Moving Draw 0 (k=0,1 moving) and air attack 52 (k=5 airborne).
  * Keep k=2,3,4 Finisher 5 gated; Guard 18 allowed above when ready. */
 if ((k == 0u || k == 1u) && row[1] == 0u) {
  if (g_tf_combat.moving_draws != 0xffffffffu) g_tf_combat.moving_draws++;
  return;
 }
 if (k == 5u && row[1] == 52u) {
  if (g_tf_combat.air_indirect_52 != 0xffffffffu) g_tf_combat.air_indirect_52++;
  return;
 }
 unsigned idx = k < 9u ? k : 8u, orig = row[1];
 if (g_tf_combat.indirect_gated[idx] != 0xffffffffu) g_tf_combat.indirect_gated[idx]++;
 if (!(g_tf_combat.logged_indirects & (1u << idx))) {
  g_tf_combat.logged_indirects |= 1u << idx;
  TF_COMBAT_LOG("tonfa-combat: gated indirect k=%u (orig=0x10/%u)", k, orig);
 }
 row[0] = 1u;
 row[1] = (k <= 1u) ? 1u : 0u;
 row[2] = 0u;
}
#endif
#endif
