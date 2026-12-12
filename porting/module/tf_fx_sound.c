/* W27 (W10b): Tonfa runtime effects and sounds (combat build only).
 *
 * Runtime invariants (fixes-matrix #1, #2, #8, #18, #29, #32; Decision 10, 33):
 *  - Active ONLY under WP_TF_ENGINE && WP_TF_COMBAT_TEST; default/smoke/MS untouched.
 *  - Every effect post stamps req+0x0c = hunter+0x1054 (area stamp).
 *  - Persistent Charge Hold auras (0xfaa:0x34/36/38) attach to hunter (+0xd0 = p)
 *    so proxy+0x1ac != 0 (avoids 5s unattached timeout) and end via deferred kill.
 *  - Deferred kill checks unit_state != 0 && proxy_state == 1 before MS_EFX_STOP.
 *  - Proxy-cap hygiene checks GU live counter *(int32_t*)MAIN(0x1850a50) < 136
 *    before periodic aura pulses (144 hard cap).
 *  - Motion sound cues obey hit-stop replay guard (m != snd_mot || f + 2.0f < snd_frame),
 *    independent xorshift32 PRNG, and TF_WH750_HAS_MODEL_BANK == 0 model-bank gate.
 *  - Hit-tier sounds hook existing 0x1802cc (0 new hook sites) for WP_TONFA only,
 *    posting we11 cues 544/545/546 and invoking native aux branch 0x180c84.
 *  - Decision 33: NO proc-8 / Elder-shiny effect exists or can be posted.
 *  - VFX2: the engine builds a posted converted effect from its PEL record, whose transform mode decides where it goes.
 *    The Tonfa records had mode 0 (follow the post's target); a world post has no target, so the effect was built at
 *    the record position (the world origin) and nothing showed at the hunter or the monster. World posts now use
 *    PEL records with transform mode 3 (tools/tonfa/build_fx.py world_tail: the engine copies the request's world
 *    position into the effect), so they need no runtime help. The effects posted ATTACHED to the hunter (charge
 *    flash / aura / launch, Kenbu hand auras, EX Evade) keep mode 0 and their proxy's child effects are moved to the
 *    hunter's joint every tick (tf_fx_track_*; the same child move ms_act.c fx_follow does for the MS carriers).
 * GPL-3.0-or-later. */
#include "ms.h"
#include "tf_fx_sound.h"

struct tf_fx_sound_stats g_tf_fx_sound;

#if defined(WP_TF_ENGINE) && defined(WP_TF_COMBAT_TEST)
#include "tf_engine.h"
#include "tf_fxposts.inc"
#include "tf_sound_data.inc"

#define TF_FX_HUNTERS 5u
/* W29 (MP2, R17 minor): 32 deferred-kill slots so 4 simultaneous charging Tonfas never drop kills. */
#define TF_FX_KILL_CAP 32u
#define TF_FX_PROXY_SOFT_CAP 136
#define TF_PROXY_VT 0x1731578u

struct tf_fx_kill_slot {
 void *h;
 uint16_t pel_id;
 uint8_t ttl;
 uint8_t used;
};

struct tf_fx_hunter {
 struct tf_state *st;
 uint8_t *owner;
 /* Motion FX cursor */
 uint32_t fx_mot;
 uint32_t fx_done;
 float fx_frame;
 uint16_t fx_first;
 /* Motion sound cursor */
 uint32_t snd_mot;
 uint32_t snd_done;
 uint32_t snd_rng;
 float snd_frame;
 float snd_floor;
 uint16_t snd_first;
 /* Persistent Charge Hold aura + timers */
 void *charge_aura_h;
 uint16_t charge_aura_id;
 uint8_t last_charge_phase;
 uint8_t last_charge_hold;
 float charge_loop_t;
 /* Charge release launch / impact tracking */
 uint32_t release_gen;
 uint8_t release_impacted;
 /* EX armed / Kenbu aura / EX evade hand-carrier tracking */
 float ex_armed_t;
 float kenbu_aura_t;
 float evade_trail_t;
 void *hand_aura_h[2];
 uint16_t hand_aura_id[2];
 uint8_t hand_aura_kind; /* 0=none, 1=kenbu, 2=evade */
 /* Edge detectors for code sounds & evade start */
 int32_t last_combo;
 uint16_t last_buff;
 /* W29 (MP2, R17 minor): area-transition / area-255 persistent-aura flush */
 uint8_t last_area;
 uint8_t area_valid;
};

static struct tf_fx_hunter s_fx_hunters[TF_FX_HUNTERS];
static struct tf_fx_kill_slot s_fx_kill[TF_FX_KILL_CAP];

static float tf_root(float x)
{
 float r;
 __asm__("vsqrt.f32 %0, %1" : "=t"(r) : "t"(x));
 return r;
}

static int tf_fx_ptr_ok(uint32_t v)
{
 return v >= MS_HEAP_POINTER_MIN && v < MS_HEAP_POINTER_END && !(v & 3u);
}

static int tf_fx_mine(void *hp, uint32_t pel_id)
{
 uint32_t h = (uint32_t)(uintptr_t)hp;
 uint32_t pel, list, idx, recs, rec;
 if (!tf_fx_ptr_ok(h) || FIELD(uint32_t, h, 0) != MAIN(TF_PROXY_VT)) return 0;
 pel = FIELD(uint32_t, h, 0x34);
 list = FIELD(uint32_t, h, 0x40);
 if (!tf_fx_ptr_ok(pel) || list > 2u) return 0;
 idx = FIELD(uint32_t, h, 0x44);
 if (idx >= FIELD(uint32_t, pel + list * 0x14u, 0x68)) return 0;
 recs = FIELD(uint32_t, pel + list * 0x14u, 0x74);
 if (!tf_fx_ptr_ok(recs)) return 0;
 rec = FIELD(uint32_t, recs, idx * 4u);
 if (!tf_fx_ptr_ok(rec)) return 0;
 if (FIELD(uint16_t, rec, 0x50) != pel_id) return 0;
 return (FIELD(uint32_t, h, 0xc) & 7u) < 3u && FIELD(uint8_t, h, 0x30) < 2u;
}

static int tf_fx_proxy_budget_ok(int is_periodic_aura)
{
 int32_t live = FIELD(int32_t, MAIN(0x1850a50), 0);
 if (is_periodic_aura && live >= TF_FX_PROXY_SOFT_CAP) {
  if (g_tf_fx_sound.proxy_cap_drops != 0xffffffffu) g_tf_fx_sound.proxy_cap_drops++;
  return 0;
 }
 return 1;
}

static void tf_fx_kill_defer(void *hp, uint16_t pel_id)
{
 if (!hp || !tf_fx_mine(hp, pel_id)) return;
 uint32_t ustate = FIELD(uint32_t, hp, 0xc) & 7u;
 uint8_t pstate = FIELD(uint8_t, hp, 0x30);
 if (ustate != 0u && pstate == 1u) {
  MS_EFX_STOP(hp, 1u);
  if (g_tf_fx_sound.deferred_kills_completed != 0xffffffffu) g_tf_fx_sound.deferred_kills_completed++;
  return;
 }
 /* fixes-matrix #8: proxy still at unit_state==0 or loading step; defer kill. */
 for (unsigned i = 0; i < TF_FX_KILL_CAP; i++) {
  if (s_fx_kill[i].used && s_fx_kill[i].h == hp && s_fx_kill[i].pel_id == pel_id) return;
 }
 for (unsigned i = 0; i < TF_FX_KILL_CAP; i++) {
  if (!s_fx_kill[i].used) {
   s_fx_kill[i].h = hp;
   s_fx_kill[i].pel_id = pel_id;
   s_fx_kill[i].ttl = 16u;
   s_fx_kill[i].used = 1u;
   if (g_tf_fx_sound.deferred_kills_queued != 0xffffffffu) g_tf_fx_sound.deferred_kills_queued++;
   return;
  }
 }
}

static void tf_fx_kill_tick(void)
{
 for (unsigned i = 0; i < TF_FX_KILL_CAP; i++) {
  struct tf_fx_kill_slot *k = &s_fx_kill[i];
  if (!k->used) continue;
  if (!tf_fx_mine(k->h, k->pel_id)) {
   k->used = 0u;
   k->h = 0;
   continue;
  }
  uint32_t ustate = FIELD(uint32_t, k->h, 0xc) & 7u;
  uint8_t pstate = FIELD(uint8_t, k->h, 0x30);
  if (ustate != 0u && pstate == 1u) {
   MS_EFX_STOP(k->h, 1u);
   k->used = 0u;
   k->h = 0;
   if (g_tf_fx_sound.deferred_kills_completed != 0xffffffffu) g_tf_fx_sound.deferred_kills_completed++;
   continue;
  }
  if (k->ttl <= 1u) {
   MS_EFX_STOP(k->h, 1u);
   k->used = 0u;
   k->h = 0;
   if (g_tf_fx_sound.deferred_kills_completed != 0xffffffffu) g_tf_fx_sound.deferred_kills_completed++;
  } else {
   k->ttl--;
  }
 }
}

static void tf_fx_log(const char *tag, uint32_t a, uint32_t b, uint32_t c)
{
#ifndef WP_TF_RELEASE
 if (g_tf_fx_sound.fx_logged < 64u) {
  g_tf_fx_sound.fx_logged++;
  logf("tonfa-fx: %s a=%u b=%u c=%x", tag, a, b, c);
 }
#else
 (void)tag; (void)a; (void)b; (void)c;
#endif
}

static void tf_snd_log(const char *tag, uint32_t req, uint32_t mot, int frame)
{
#ifndef WP_TF_RELEASE
 if (g_tf_fx_sound.snd_logged < 64u) {
  g_tf_fx_sound.snd_logged++;
  logf("tonfa-snd: %s req=%u mot=%u f=%d", tag, req, mot, frame);
 }
#else
 (void)tag; (void)req; (void)mot; (void)frame;
#endif
}

/* A joint-relative follow target (attached posts); NULL = a static world post at world_pos. */
struct tf_fx_follow {
 uint16_t joint;
 int16_t ox, oy, oz;
};
static void tf_fx_track_add(uint8_t *p, void *h, uint32_t pel_id, const float *world_pos,
                            const struct tf_fx_follow *fol);

/* Area-stamped PEL post helper (fixes-matrix #1 & #2). */
static void *tf_fx_post_raw(uint8_t *p, uint32_t pel_id, const float *world_pos,
                            const float *rot_deg, void *attach_model, const struct tf_fx_follow *fol)
{
 if (!p) return 0;
 void *pel = FIELD(void *, p, 0x3304);
 if (!pel) {
  if (g_tf_fx_sound.pel_null_drops != 0xffffffffu) g_tf_fx_sound.pel_null_drops++;
  return 0;
 }
 uint32_t buf[0x100 / 4 + 4];
 void *req = (void *)(((uintptr_t)buf + 15u) & ~(uintptr_t)15u);
 MS_REQ_CTOR(req);
 FIELD(void *, req, 0x04) = p;
 FIELD(uint8_t, req, 0x0c) = FIELD(uint8_t, p, 0x1054); /* area stamp */
 FIELD(uint32_t, req, 0x14) |= 0x80000u;
 FIELD(uint32_t, req, 0x6c) = 3u;
 if (world_pos) {
  FIELD(uint32_t, req, 0x1c) |= 1u;
  FIELD(float, req, 0xc0) = world_pos[0];
  FIELD(float, req, 0xc4) = world_pos[1];
  FIELD(float, req, 0xc8) = world_pos[2];
  FIELD(float, req, 0xcc) = 0.0f;
 }
 if (rot_deg) {
  FIELD(uint32_t, req, 0x14) |= 2u;
  FIELD(float, req, 0x30) = rot_deg[0];
  FIELD(float, req, 0x34) = rot_deg[1];
  FIELD(float, req, 0x38) = rot_deg[2];
  FIELD(float, req, 0x3c) = 0.0f;
 }
 if (attach_model) {
  FIELD(void *, req, 0xd0) = attach_model;
 }
 void *h = MS_POST(p, pel, 1u, pel_id, req, 0);
 MS_REQ_DTOR(req);
 g_tf_fx_sound.last_pel_id = pel_id;
 if (h) tf_fx_track_add(p, h, pel_id, world_pos, fol);
 return h;
}

static const float *tf_joint_mat(const uint8_t *u, uint32_t joint)
{
 if (!u || joint >= 255u) return 0;
 const uint8_t *ids = FIELD(const uint8_t *, u, 0x498);
 const uint8_t *js = FIELD(const uint8_t *, u, 0x494);
 if (!ids || !js || ids[joint] == 0xffu) return 0;
 return (const float *)(js + 0xa0u * ids[joint] + 0x10u);
}

static void tf_yaw_offset_pos(const uint8_t *p, uint32_t joint, int16_t ox, int16_t oy, int16_t oz,
                              int use_joint_axes, float out_pos[3], float out_rot[3])
{
 float yaw_deg = FIELD(uint16_t, p, 0xfec) * (360.0f / 65536.0f);
 out_rot[0] = 0.0f;
 out_rot[1] = yaw_deg;
 out_rot[2] = 0.0f;
 const float *m = tf_joint_mat(p, joint);
 if (m) {
  if (use_joint_axes) {
   for (int k = 0; k < 3; k++) {
    out_pos[k] = (float)ox * m[k] + (float)oy * m[4 + k] + (float)oz * m[8 + k] + m[12 + k];
   }
   float sx = tf_root(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
   if (sx < 1e-6f) sx = 1.0f;
   float s2 = -m[2] / sx;
   if (s2 > 1.0f) s2 = 1.0f;
   if (s2 < -1.0f) s2 = -1.0f;
   out_rot[0] = atan2f_gu(m[6], m[10]) * 57.29578f;
   out_rot[1] = atan2f_gu(s2, tf_root(1.0f - s2 * s2)) * 57.29578f;
   out_rot[2] = atan2f_gu(m[1], m[0]) * 57.29578f;
   return;
  }
  float yaw = FIELD(uint16_t, p, 0xfec) * MS_U16_RAD;
  float c = cosf_gu(yaw), sn = sinf_gu(yaw);
  out_pos[0] = m[12] + c * (float)ox + sn * (float)oz;
  out_pos[1] = m[13] + (float)oy;
  out_pos[2] = m[14] + c * (float)oz - sn * (float)ox;
  return;
 }
 float yaw = FIELD(uint16_t, p, 0xfec) * MS_U16_RAD;
 float c = cosf_gu(yaw), sn = sinf_gu(yaw);
 out_pos[0] = FIELD(float, p, 0x40) + c * (float)ox + sn * (float)oz;
 out_pos[1] = FIELD(float, p, 0x44) + (float)oy;
 out_pos[2] = FIELD(float, p, 0x48) + c * (float)oz - sn * (float)ox;
}

/* Attached-effect tracker (VFX2). An effect posted attached to the hunter is created by the proxy's own start step AFTER
 * the post, from a mode 0 PEL record (it follows the target but at the record's joint 0xffff = the hunter origin, not
 * the bone the poster wants). The proxy's child effects (+0x150 / +0x154 when +0x158 == 0, count +0x15c, vtable
 * 0x17317dc) take their position from child+0x40..0x4c, which is what MS_EFX_SET_POS (0x32a45c) writes; so every
 * attached post is tracked and its children are moved to the requested joint (+ offset) on every tick of the owner.
 * World posts are NOT tracked (tf_fx_track_add returns on fol == 0): their PEL records place them. A child pointer is
 * validated on every write (the proxy keeps a stale child after its effect ended; writing through it crashed the
 * guest in testing). */
#define TF_FX_TRACK_CAP 64u
#define TF_FX_TRACK_TTL 900u
#define TF_FX_CHILD_VT 0x17317dcu

struct tf_fx_track {
 void *h;
 uint8_t *owner;
 uint16_t pel_id;
 uint16_t age;
 uint16_t joint;
 int16_t ox, oy, oz;
 uint8_t follow;
 uint8_t used;
 float pos[3];
};
static struct tf_fx_track s_fx_track[TF_FX_TRACK_CAP];

static void tf_fx_track_add(uint8_t *p, void *h, uint32_t pel_id, const float *world_pos,
                            const struct tf_fx_follow *fol)
{
 struct tf_fx_track *t = 0;
 /* World posts are placed by the PEL record tail (transform mode 3, build_fx.py world_tail); only effects attached to
  * the hunter (fol != 0) are moved here. */
 if (!fol) return;
 for (unsigned i = 0; i < TF_FX_TRACK_CAP; i++) {
  if (!s_fx_track[i].used) { t = &s_fx_track[i]; break; }
 }
 if (!t) {
  /* Full: take over the oldest entry (its effect then stays where the engine put it). */
  t = &s_fx_track[0];
  for (unsigned i = 1; i < TF_FX_TRACK_CAP; i++) {
   if (s_fx_track[i].age > t->age) t = &s_fx_track[i];
  }
  if (g_tf_fx_sound.fx_track_dropped != 0xffffffffu) g_tf_fx_sound.fx_track_dropped++;
 }
 t->h = h;
 t->owner = p;
 t->pel_id = (uint16_t)pel_id;
 t->age = 0u;
 t->used = 1u;
 if (fol) {
  t->follow = 1u;
  t->joint = fol->joint;
  t->ox = fol->ox;
  t->oy = fol->oy;
  t->oz = fol->oz;
  t->pos[0] = t->pos[1] = t->pos[2] = 0.0f;
 } else {
  t->follow = 0u;
  t->joint = 0xffffu;
  t->ox = t->oy = t->oz = 0;
  if (world_pos) {
   t->pos[0] = world_pos[0];
   t->pos[1] = world_pos[1];
   t->pos[2] = world_pos[2];
  } else {
   /* No target at all: put it on the hunter (never leave it at the world origin). */
   t->follow = 1u;
  }
 }
 if (g_tf_fx_sound.fx_tracked != 0xffffffffu) g_tf_fx_sound.fx_tracked++;
}

static unsigned tf_fx_move_children(void *h, const float *pos)
{
 uint8_t *hp = (uint8_t *)h;
 unsigned moved = 0u;
 if (FIELD(uint8_t, hp, 0x158) != 0u) return 0u;
 uint32_t kids = FIELD(uint32_t, hp, 0x15c);
 for (uint32_t k = 0; k < 2u && k < kids; k++) {
  uint32_t e = FIELD(uint32_t, hp, 0x150 + 4u * k);
  if (!tf_fx_ptr_ok(e) || FIELD(uint32_t, e, 0) != MAIN(TF_FX_CHILD_VT)) continue;
  FIELD(float, e, 0x40) = pos[0];
  FIELD(float, e, 0x44) = pos[1];
  FIELD(float, e, 0x48) = pos[2];
  FIELD(float, e, 0x4c) = 0.0f;
  moved++;
 }
 return moved;
}

/* Once per tick per hunter (cb32): move the tracked effects that hunter posted. */
static void tf_fx_track_tick(uint8_t *owner)
{
 for (unsigned i = 0; i < TF_FX_TRACK_CAP; i++) {
  struct tf_fx_track *t = &s_fx_track[i];
  if (!t->used || t->owner != owner) continue;
  if (t->age >= TF_FX_TRACK_TTL || !tf_fx_mine(t->h, t->pel_id)) {
   t->used = 0u;
   t->h = 0;
   continue;
  }
  if (t->age != 0xffffu) t->age++;
  float fpos[3], frot[3];
  const float *pos = t->pos;
  if (t->follow) {
   tf_yaw_offset_pos(owner, t->joint, t->ox, t->oy, t->oz, 0, fpos, frot);
   pos = fpos;
  }
  if (tf_fx_move_children(t->h, pos) && g_tf_fx_sound.fx_track_moves != 0xffffffffu) g_tf_fx_sound.fx_track_moves++;
 }
}

static void tf_fx_clear_hand_auras(struct tf_fx_hunter *h)
{
 for (unsigned i = 0; i < 2u; i++) {
  if (h->hand_aura_h[i]) {
   tf_fx_kill_defer(h->hand_aura_h[i], h->hand_aura_id[i]);
   h->hand_aura_h[i] = 0;
   h->hand_aura_id[i] = 0;
  }
 }
 h->hand_aura_kind = 0u;
}

static void tf_fx_clear_charge_aura(struct tf_fx_hunter *h)
{
 if (h->charge_aura_h) {
  tf_fx_kill_defer(h->charge_aura_h, h->charge_aura_id);
  h->charge_aura_h = 0;
  h->charge_aura_id = 0;
 }
}

static void tf_fx_reset_hunter(struct tf_fx_hunter *h, struct tf_state *s)
{
 tf_fx_clear_charge_aura(h);
 tf_fx_clear_hand_auras(h);
 h->st = s;
 h->owner = s ? s->owner : 0;
 h->fx_mot = 0xffffffffu;
 h->fx_done = 0u;
 h->fx_frame = 0.0f;
 h->fx_first = 0u;
 h->snd_mot = 0xffffffffu;
 h->snd_done = 0u;
 h->snd_frame = 0.0f;
 h->snd_floor = 0.0f;
 h->snd_first = 0u;
 h->last_charge_phase = 0u;
 h->last_charge_hold = 0u;
 h->charge_loop_t = 0.0f;
 h->release_gen = 0u;
 h->release_impacted = 0u;
 h->ex_armed_t = 0.0f;
 h->kenbu_aura_t = 0.0f;
 h->evade_trail_t = 0.0f;
 h->last_combo = s ? s->gauges.combo : 0;
 h->last_buff = s ? s->gauges.buff : 0;
 h->last_area = (s && s->owner) ? FIELD(uint8_t, s->owner, 0x1054) : 0u;
 h->area_valid = (s && s->owner) ? 1u : 0u;
}

static struct tf_fx_hunter *tf_fx_hunter_of(struct tf_state *s)
{
 if (!s || !s->owner) return 0;
 struct tf_fx_hunter *empty = 0;
 for (unsigned i = 0; i < TF_FX_HUNTERS; i++) {
  if (s_fx_hunters[i].st == s) {
   if (s_fx_hunters[i].owner != s->owner) tf_fx_reset_hunter(&s_fx_hunters[i], s);
   return &s_fx_hunters[i];
  }
  if (!s_fx_hunters[i].st && !empty) empty = &s_fx_hunters[i];
 }
 /* W29 (MP2, R17 minor): evict a departed hunter slot (not live in sPlayer[0..3])
  * before falling back, so slot 0 (local hunter) is never clobbered. */
 if (!empty) {
  uint8_t *mgr = *(uint8_t **)MAIN(0x1885b58);
  for (unsigned i = 0; i < TF_FX_HUNTERS; i++) {
   unsigned live = 0u;
   for (unsigned j = 0; mgr && j < MS_PLAYERS; j++) {
    if (FIELD(uint8_t *, mgr, 0x1c + 4u * j) == s_fx_hunters[i].owner) live = 1u;
   }
   if (!live) { empty = &s_fx_hunters[i]; break; }
  }
 }
 if (!empty) empty = &s_fx_hunters[TF_FX_HUNTERS - 1u];
 tf_fx_reset_hunter(empty, s);
 return empty;
}

void tf_fx_sound_release(struct tf_state *s)
{
 if (!s) return;
 for (unsigned i = 0; i < TF_FX_HUNTERS; i++) {
  if (s_fx_hunters[i].st == s) {
   tf_fx_clear_charge_aura(&s_fx_hunters[i]);
   tf_fx_clear_hand_auras(&s_fx_hunters[i]);
   s_fx_hunters[i].st = 0;
   s_fx_hunters[i].owner = 0;
   s_fx_hunters[i].area_valid = 0u;
   break;
  }
 }
}

static int tf_snd_post_checked(uint8_t *p, unsigned bank, unsigned req, const char *tag)
{
 if (!p || req == 0xffffu) return 0;
 typedef void *(*get_t)(void *, unsigned);
 void *res = FN(get_t, 0x4d5e14)(p + 0x111c, bank);
 if (!res) {
  if (g_tf_fx_sound.snd_res_null_drops != 0xffffffffu) g_tf_fx_sound.snd_res_null_drops++;
  return 0;
 }
 int ok = ms_sound_post(p, bank, req);
 if (ok) {
  g_tf_fx_sound.last_snd_req = req;
  tf_snd_log(tag, req, CUR_MOTION(p), (int)MS_FRAME(p));
 }
 return ok;
}

static int tf_snd_post_code(uint8_t *p, unsigned csnd_id, const char *tag)
{
 if (!p || csnd_id >= TF_NCODE_SOUNDS) return 0;
 const TfCodeSound *c = &tf_code_sounds[csnd_id];
 if (c->is_2d && !MS_IS_LOCAL(p)) return 0;
 int ok = tf_snd_post_checked(p, 4u, c->gu_req, tag);
 if (ok && g_tf_fx_sound.code_snd_posted != 0xffffffffu) g_tf_fx_sound.code_snd_posted++;
 return ok;
}

void *tf_fx_post_code(struct tf_state *s, unsigned code_id, const float *pos, const float *rot_deg)
{
 if (!s || !s->owner || code_id >= TF_NCODE_FX) return 0;
 const TfFxCodePost *c = &tf_code_fx[code_id];
 uint8_t *p = s->owner;
 int periodic = (c->flags & (TF_FX_FLAG_THROTTLE_8T | TF_FX_FLAG_BOTH_HANDS_LR)) != 0u &&
                code_id != TF_FX_EX_EVADE_START;
 if (code_id == TF_FX_EX_ARMED_PULSE) periodic = 1;
 if (!tf_fx_proxy_budget_ok(periodic)) return 0;

 float local_pos[3], local_rot[3];
 const float *use_pos = pos;
 const float *use_rot = rot_deg;
 void *attach = 0;

 if (c->follow_mode == 1u) {
  /* Hunter bone attached (persistent charge auras MUST have attach != 0). */
  attach = p;
  use_pos = 0;
  use_rot = 0;
 } else if (c->follow_mode == 2u) {
  /* Ground-snapped world post. */
  if (!use_pos) {
   tf_yaw_offset_pos(p, c->gu_joint, c->off_x, c->off_y, c->off_z, 0, local_pos, local_rot);
   local_pos[1] = MS_GROUND_Y(p);
   use_pos = local_pos;
   use_rot = local_rot;
  }
 } else if (c->follow_mode == 0u) {
  if (!use_pos) {
   tf_yaw_offset_pos(p, c->gu_joint, c->off_x, c->off_y, c->off_z, 0, local_pos, local_rot);
   use_pos = local_pos;
   if (!use_rot) use_rot = local_rot;
  }
 }

 void *first = 0;
 for (uint32_t r = 0; r < c->pel_count; r++) {
  struct tf_fx_follow fol;
  fol.joint = c->gu_joint;
  fol.ox = c->off_x;
  fol.oy = c->off_y;
  fol.oz = c->off_z;
  void *x = tf_fx_post_raw(p, (uint32_t)c->pel_id + r, use_pos, use_rot, attach, attach ? &fol : 0);
  if (!first) first = x;
  if (x && g_tf_fx_sound.code_fx_posted != 0xffffffffu) g_tf_fx_sound.code_fx_posted++;
 }
 if (first) tf_fx_log("code", code_id, c->pel_id, (uint32_t)(uintptr_t)first);
 return first;
}

/* VFX3: Ryuki monster-side effects. The 15 TF_FXR_* kinds are the contiguous TF_FX_RYUKI_HIT_GREEN..TAIL_SPLASH codes. */
_Static_assert(TF_FX_RYUKI_TAIL_SPLASH - TF_FX_RYUKI_HIT_GREEN + 1 == TF_FXR_COUNT, "Ryuki FX kinds");
void *tf_fx_post_ryuki(struct tf_state *s, unsigned kind, const float *pos)
{
 if (!s || !pos || kind >= TF_FXR_COUNT) return 0;
 return tf_fx_post_code(s, TF_FX_RYUKI_HIT_GREEN + kind, pos, 0);
}

static void tf_fx_post_both_hands(struct tf_state *s, struct tf_fx_hunter *h,
                                  unsigned code_id, uint8_t kind)
{
 if (!s || !s->owner || !h || code_id >= TF_NCODE_FX) return;
 int periodic = (code_id != TF_FX_EX_EVADE_START);
 if (!tf_fx_proxy_budget_ok(periodic)) return;
 const TfFxCodePost *c = &tf_code_fx[code_id];
 uint8_t *p = s->owner;
 tf_fx_clear_hand_auras(h);
 for (unsigned side = 0; side < 2u; side++) {
  uint8_t *w = FIELD(uint8_t *, p, 0x23a0u + 4u * side);
  void *x = 0;
  struct tf_fx_follow fol;
  fol.joint = side == 0u ? 8u : 12u;
  fol.ox = fol.oy = fol.oz = 0;
  if (w) {
   x = tf_fx_post_raw(p, c->pel_id, 0, 0, w, &fol);
  } else {
   float pos[3], rot[3];
   tf_yaw_offset_pos(p, fol.joint, 0, 0, 0, 0, pos, rot);
   x = tf_fx_post_raw(p, c->pel_id, pos, rot, p, &fol);
  }
  if (x) {
   h->hand_aura_h[side] = x;
   h->hand_aura_id[side] = c->pel_id;
   if (g_tf_fx_sound.code_fx_posted != 0xffffffffu) g_tf_fx_sound.code_fx_posted++;
  }
 }
 h->hand_aura_kind = kind;
 if (h->hand_aura_h[0] || h->hand_aura_h[1]) {
  tf_fx_log("hands-lr", code_id, c->pel_id, (uint32_t)(uintptr_t)h->hand_aura_h[0]);
 }
}

static int tf_is_charge_hold_action(unsigned a)
{
 return a == 46u || a == 59u || a == 87u || a == 94u;
}

static int tf_is_charge_release_action(unsigned a)
{
 return a == 47u || a == 50u || a == 51u ||
        (a >= 88u && a <= 90u) || (a >= 95u && a <= 97u) ||
        (a >= 127u && a <= 135u);
}

static void tf_fx_fire_release_impact(struct tf_state *s, struct tf_fx_hunter *h)
{
 if (!s || !s->owner || !h || h->release_impacted) return;
 h->release_impacted = 1u;
 unsigned a = s->action;
 unsigned imp_id = TF_FX_CHARGE_IMP_LV1;
 if (a == 51u || a == 129u || a == 132u || a == 135u) imp_id = TF_FX_CHARGE_IMP_LV3;
 else if (a == 50u || a == 90u || a == 96u || a == 128u || a == 131u || a == 134u) imp_id = TF_FX_CHARGE_IMP_LV2;
 tf_fx_post_code(s, imp_id, 0, 0);
 if (a == 51u) tf_snd_post_code(s->owner, TF_CSND_CHARGE_IMPACT_LV3, "charge-imp3");

 /* EX Charge Release shockwaves (127..135). */
 if (a == 127u) tf_fx_post_code(s, TF_FX_EX_WAVE_1, 0, 0);
 else if (a == 128u) tf_fx_post_code(s, TF_FX_EX_WAVE_2, 0, 0);
 else if (a == 129u) tf_fx_post_code(s, TF_FX_EX_WAVE_4, 0, 0);
 else if (a >= 130u && a <= 132u) tf_fx_post_code(s, TF_FX_EX_WAVE_3, 0, 0);
 else if (a >= 133u && a <= 135u) tf_fx_post_code(s, TF_FX_EX_WAVE_AIR, 0, 0);
}

static void tf_motion_fx_tick(uint8_t *p, struct tf_fx_hunter *h)
{
 uint32_t m = CUR_MOTION(p);
 float f = MS_FRAME(p);
 if (m != h->fx_mot || f + 2.0f < h->fx_frame) {
  h->fx_mot = m;
  h->fx_done = 0u;
  unsigned lo = 0u, hi = TF_NMOTION_FX;
  while (lo < hi) {
   unsigned mid = (lo + hi) / 2u;
   if ((uint32_t)tf_motion_fx[mid].slot + 5000u < m) lo = mid + 1u;
   else hi = mid;
  }
  h->fx_first = (uint16_t)lo;
 }
 h->fx_frame = f;
 if (m < 5000u || m >= 6000u) return;
 uint32_t slot = m - 5000u;
 for (unsigned k = 0u; k < 32u && (unsigned)h->fx_first + k < TF_NMOTION_FX; k++) {
  const TfFxMotionPost *row = &tf_motion_fx[h->fx_first + k];
  if (row->slot != slot) break;
  if (h->fx_done & (1u << k)) continue;
  if (!MS_REACHED(p, (float)row->frame)) continue;
  h->fx_done |= 1u << k;
  void *first = 0;
  for (uint32_t r = 0; r < row->pel_count; r++) {
   uint32_t id = (uint32_t)row->pel_id + r;
   void *x = 0;
   if (row->mode == 1u) {
    struct tf_fx_follow fol;
    fol.joint = row->gu_joint;
    fol.ox = row->off_x;
    fol.oy = row->off_y;
    fol.oz = row->off_z;
    x = tf_fx_post_raw(p, id, 0, 0, p, &fol);
   } else {
    float pos[3], rot[3];
    int use_joint = (row->mode == 0u);
    tf_yaw_offset_pos(p, row->gu_joint, row->off_x, row->off_y, row->off_z, use_joint, pos, rot);
    if (row->mode == 2u || row->mode == 3u) pos[1] = MS_GROUND_Y(p);
    if (row->mode == 3u || row->mode == 5u) rot[1] += 90.0f;
    x = tf_fx_post_raw(p, id, pos, rot, 0, 0);
   }
   if (!first) first = x;
   if (x && g_tf_fx_sound.motion_fx_posted != 0xffffffffu) g_tf_fx_sound.motion_fx_posted++;
  }
  if (first) tf_fx_log("mot", slot, row->pel_id, (uint32_t)(uintptr_t)first);
 }
}

static void tf_motion_snd_tick(uint8_t *p, struct tf_state *s, struct tf_fx_hunter *h)
{
 uint32_t m = CUR_MOTION(p);
 float f = MS_FRAME(p);
 /* fixes-matrix #29: hit-stop can rewind a frame; only reset on motion change
  * or wrap (f + 2.0f < snd_frame). */
 if (m == h->snd_mot && f < h->snd_frame && f + 2.0f >= h->snd_frame) {
  if (g_tf_fx_sound.hitstop_replays_blocked != 0xffffffffu) g_tf_fx_sound.hitstop_replays_blocked++;
 }
 if (m != h->snd_mot || f + 2.0f < h->snd_frame) {
  h->snd_mot = m;
  h->snd_done = 0u;
  h->snd_floor = (s->enabled && s->group == 1u) ? s->motion.start_frame : 0.0f;
  unsigned lo = 0u, hi = TF_NSOUNDS;
  while (lo < hi) {
   unsigned mid = (lo + hi) / 2u;
   if ((uint32_t)tf_sounds[mid].slot + 5000u < m) lo = mid + 1u;
   else hi = mid;
  }
  h->snd_first = (uint16_t)lo;
 }
 h->snd_frame = f;
 if (m < 5000u || m >= 6000u) return;
 uint32_t slot = m - 5000u;
 for (unsigned k = 0u; k < 32u && (unsigned)h->snd_first + k < TF_NSOUNDS; k++) {
  const TfSoundEvent *e = &tf_sounds[h->snd_first + k];
  if (e->slot != slot) break;
  if (h->snd_done & (1u << k)) continue;
  if ((float)e->frame < h->snd_floor) { h->snd_done |= 1u << k; continue; }
  if (!MS_REACHED(p, (float)e->frame)) continue;
  h->snd_done |= 1u << k;

  /* Decision 10 / W9 §2.3: wh750 has NO model sound bank; skip bank==2 cleanly. */
  if (e->bank == 2u) {
   if (!TF_WH750_HAS_MODEL_BANK) {
    if (g_tf_fx_sound.model_bank_skipped != 0xffffffffu) g_tf_fx_sound.model_bank_skipped++;
    continue;
   }
  }
  /* Preserve Short/Long mode condition gate for L2 catalog model banks. */
  if ((e->cond == TF_SND_COND_SHORT && s->mode != 0u) ||
      (e->cond == TF_SND_COND_LONG && s->mode != 2u)) {
   if (g_tf_fx_sound.cond_snd_skipped != 0xffffffffu) g_tf_fx_sound.cond_snd_skipped++;
   continue;
  }

  unsigned total = 0u, req = e->req[0];
  for (unsigned j = 0; j < 4u; j++) total += e->weight[j];
  if (total) {
   if (!h->snd_rng) h->snd_rng = (uint32_t)(uintptr_t)p ^ 0x9e3779b9u;
   uint32_t x = h->snd_rng;
   x ^= x << 13; x ^= x >> 17; x ^= x << 5;
   h->snd_rng = x;
   unsigned pick = x % total;
   for (unsigned j = 0; j < 4u; j++) {
    if (pick < e->weight[j]) { req = e->req[j]; break; }
    pick -= e->weight[j];
   }
  }
  if (tf_snd_post_checked(p, e->bank, req, "mot")) {
   if (g_tf_fx_sound.motion_snd_posted != 0xffffffffu) g_tf_fx_sound.motion_snd_posted++;
  }
 }
}

static void tf_state_fx_snd_tick(struct tf_state *s, struct tf_fx_hunter *h)
{
 uint8_t *p = s->owner;
 float tk = FIELD(float, p, 0x1c) * 0.5f;
 if (!(tk >= 0.0f && tk <= 60.0f)) tk = 0.0f;

 /* 1. Combo Gauge MAX / Expire 2D code sounds (local hunter only). */
 int32_t combo = s->gauges.combo;
 if (h->last_combo < 2500 && combo >= 2500) {
  tf_snd_post_code(p, TF_CSND_COMBO_MAX, "combo-max");
 } else if (h->last_combo > 0 && combo == 0) {
  tf_snd_post_code(p, TF_CSND_COMBO_EXPIRE, "combo-expire");
 }
 h->last_combo = combo;

 /* 2. Charge Hold persistent auras, flashes, level-up chime, and loop sounds. */
 int in_hold = s->enabled && s->group == 1u && tf_is_charge_hold_action(s->action);
 if (in_hold) {
  uint8_t phase = s->charge.phase;
  if (!h->last_charge_hold) {
   h->last_charge_phase = 0u;
   h->charge_loop_t = 0.0f;
  }
  if (phase != h->last_charge_phase) {
   tf_fx_clear_charge_aura(h);
   if (phase == 1u) {
    void *ah = tf_fx_post_code(s, TF_FX_CHARGE_WINDUP, 0, 0);
    if (ah) {
     h->charge_aura_h = ah;
     h->charge_aura_id = tf_code_fx[TF_FX_CHARGE_WINDUP].pel_id;
     if (g_tf_fx_sound.persistent_aura_started != 0xffffffffu) g_tf_fx_sound.persistent_aura_started++;
    }
   } else if (phase == 2u) {
    tf_fx_post_code(s, TF_FX_CHARGE_LV1_FLASH, 0, 0);
    void *ah = tf_fx_post_code(s, TF_FX_CHARGE_LV1_AURA, 0, 0);
    if (ah) {
     h->charge_aura_h = ah;
     h->charge_aura_id = tf_code_fx[TF_FX_CHARGE_LV1_AURA].pel_id;
     if (g_tf_fx_sound.persistent_aura_started != 0xffffffffu) g_tf_fx_sound.persistent_aura_started++;
    }
    tf_snd_post_code(p, TF_CSND_CHARGE_LVLUP, "charge-lv1");
    h->charge_loop_t = (s->action == 87u) ? 12.0f : 25.0f;
   } else if (phase >= 3u) {
    tf_fx_post_code(s, TF_FX_CHARGE_LV2_FLASH, 0, 0);
    void *ah = tf_fx_post_code(s, TF_FX_CHARGE_LV2_AURA, 0, 0);
    if (ah) {
     h->charge_aura_h = ah;
     h->charge_aura_id = tf_code_fx[TF_FX_CHARGE_LV2_AURA].pel_id;
     if (g_tf_fx_sound.persistent_aura_started != 0xffffffffu) g_tf_fx_sound.persistent_aura_started++;
    }
    tf_snd_post_code(p, TF_CSND_CHARGE_LVLUP, "charge-lv2");
    h->charge_loop_t = (s->action == 87u) ? 12.0f : 25.0f;
   }
   h->last_charge_phase = phase;
  } else if (phase >= 2u && tk > 0.0f) {
   h->charge_loop_t -= tk;
   if (h->charge_loop_t <= 0.0f) {
    float period = (s->action == 87u) ? 12.0f : 25.0f;
    h->charge_loop_t += period;
    tf_snd_post_code(p, phase >= 3u ? TF_CSND_CHARGE_LOOP_LV2 : TF_CSND_CHARGE_LOOP_LV1, "charge-loop");
   }
  }
 } else if (h->last_charge_hold || h->charge_aura_h) {
  tf_fx_clear_charge_aura(h);
  h->last_charge_phase = 0u;
  h->charge_loop_t = 0.0f;
 }
 h->last_charge_hold = (uint8_t)in_hold;

 /* 3. Charge Release launch & dry ground impact (mot 1417>=48 or 1407>=26). */
 int in_rel = s->enabled && s->group == 1u && tf_is_charge_release_action(s->action);
 if (in_rel) {
  if (h->release_gen != s->generation) {
   h->release_gen = s->generation;
   h->release_impacted = 0u;
   tf_fx_post_code(s, TF_FX_CHARGE_LAUNCH, 0, 0);
   tf_snd_post_code(p, TF_CSND_CHARGE_LAUNCH, "charge-launch");
  }
  if (!h->release_impacted && s->action < TF_ACTION_COUNT) {
   const TfAction *act = &tf_actions[s->action];
   if (s->sample.step < act->nsteps) {
    uint16_t src_mot = tf_steps[act->step0 + s->sample.step].motion;
    if ((src_mot == 1417u && s->sample.frame >= 48.0f) ||
        (src_mot == 1407u && s->sample.frame >= 26.0f)) {
     tf_fx_fire_release_impact(s, h);
    }
   }
  }
 }

 /* 4. EX Charge Armed periodic pulse (every 5 MHF ticks while ex_armed in charge). */
 if ((in_hold || in_rel) && s->ex_armed) {
  h->ex_armed_t -= tk;
  if (h->ex_armed_t <= 0.0f) {
   h->ex_armed_t = 5.0f;
   tf_fx_post_code(s, TF_FX_EX_ARMED_PULSE, 0, 0);
  }
 } else {
  h->ex_armed_t = 0.0f;
 }

 /* 5. Sengoku Kenbu hand auras (L+R parts, every 4t Lv1/2 or 3t Lv3). */
 int in_kenbu = s->enabled && s->group == 1u && s->charge.active && tf_kenbu_action(s->action);
 unsigned k_tier = in_kenbu ? tf_kenbu_aura(&s->charge) : 0u;
 if (in_kenbu && k_tier >= 1u) {
  h->kenbu_aura_t -= tk;
  if (h->kenbu_aura_t <= 0.0f) {
   h->kenbu_aura_t = (k_tier >= 3u) ? 3.0f : 4.0f;
   unsigned cid = (k_tier >= 3u) ? TF_FX_KENBU_AURA_LV3
                : (k_tier == 2u) ? TF_FX_KENBU_AURA_LV2
                                 : TF_FX_KENBU_AURA_LV1;
   tf_fx_post_both_hands(s, h, cid, 1u);
  }
 } else {
  if (h->hand_aura_kind == 1u) tf_fx_clear_hand_auras(h);
  h->kenbu_aura_t = 0.0f;
 }

 /* 6. EX Evade buff start & trail (L+R parts, start on activation, trail every 4t). */
 uint16_t buff = s->gauges.buff;
 if (buff > 0u) {
  if (h->last_buff == 0u || (buff >= 440u && h->last_buff < 400u)) {
   tf_fx_post_both_hands(s, h, TF_FX_EX_EVADE_START, 2u);
   h->evade_trail_t = 4.0f;
  } else if (!in_kenbu) {
   h->evade_trail_t -= tk;
   if (h->evade_trail_t <= 0.0f) {
    h->evade_trail_t = 4.0f;
    tf_fx_post_both_hands(s, h, TF_FX_EX_EVADE_TRAIL, 2u);
   }
  }
 } else {
  if (h->hand_aura_kind == 2u) tf_fx_clear_hand_auras(h);
  h->evade_trail_t = 0.0f;
 }
 h->last_buff = buff;
}

static int tf_fx_cb22(struct tf_state *s, unsigned k, unsigned p_arg, const void *data)
{
 (void)k; (void)p_arg; (void)data;
 if (!s || !s->owner) return 0;
 uint8_t *p = s->owner;
 if (g_tf_fx_sound.cb22_handled != 0xffffffffu) g_tf_fx_sound.cb22_handled++;
 if (MS_IS_LOCAL(p)) MS_SHAKE(p, 0xfu, 0u);
 /* For EX Charge Releases (127..135), Event 22 fires on the exact impact frame. */
 if (s->enabled && s->group == 1u && s->action >= 127u && s->action <= 135u) {
  struct tf_fx_hunter *h = tf_fx_hunter_of(s);
  if (h) {
   if (h->release_gen != s->generation) {
    h->release_gen = s->generation;
    h->release_impacted = 0u;
   }
   tf_fx_fire_release_impact(s, h);
  }
 }
 return 1;
}

static int tf_fx_cb32(struct tf_state *s, unsigned k, unsigned p_arg, const void *data)
{
 (void)k; (void)p_arg; (void)data;
 if (!s || !s->owner) return 0;
 if (g_tf_fx_sound.cb32_ticks != 0xffffffffu) g_tf_fx_sound.cb32_ticks++;
 tf_fx_track_tick(s->owner);
 tf_fx_kill_tick();
 struct tf_fx_hunter *h = tf_fx_hunter_of(s);
 if (!h) return 1;
 /* W29 (MP2, R17 minor): flush persistent auras on area change or area 255 / quest end. */
 uint8_t area = FIELD(uint8_t, s->owner, 0x1054);
 if (area == 255u || (h->area_valid && area != h->last_area)) {
  tf_fx_clear_charge_aura(h);
  tf_fx_clear_hand_auras(h);
  h->last_charge_hold = 0u;
  h->last_charge_phase = 0u;
  h->last_area = area;
  h->area_valid = 1u;
  if (area == 255u) return 1;
 } else {
  h->last_area = area;
  h->area_valid = 1u;
 }
 tf_motion_fx_tick(s->owner, h);
 tf_motion_snd_tick(s->owner, s, h);
 tf_state_fx_snd_tick(s, h);
 return 1;
}

void tf_fx_sound_on_arm(struct tf_state *s, unsigned hit)
{
 if (!s || !s->owner) return;
 uint8_t *p = s->owner;
 /* EX Pile thrust burst + sound (tbl[105..110]: 105..107 right, 108..110 left). */
 if (hit >= 105u && hit <= 110u) {
  unsigned joint = (hit <= 107u) ? 8u : 12u;
  int16_t ox = (hit <= 107u) ? -2 : 0;
  float pos[3], rot[3];
  tf_yaw_offset_pos(p, joint, ox, 0, 250, 0, pos, rot);
  tf_fx_post_code(s, TF_FX_EX_PILE, pos, rot);
  tf_snd_post_code(p, TF_CSND_EX_PILE, "ex-pile");
  return;
 }
 /* Sengoku Kenbu punches (tbl[79..90]): tier by swing count, alt j8/j12. */
 if (s->charge.active && hit >= 79u && hit <= 90u) {
  unsigned sw = s->charge.swing;
  unsigned cid = sw <= 4u ? TF_FX_KENBU_PUNCH_T0
               : sw <= 8u ? TF_FX_KENBU_PUNCH_T1
               : sw <= 12u ? TF_FX_KENBU_PUNCH_T2
                           : TF_FX_KENBU_PUNCH_T3;
  unsigned joint = (sw & 1u) ? 8u : 12u;
  float pos[3], rot[3];
  tf_yaw_offset_pos(p, joint, 0, 0, 0, 0, pos, rot);
  tf_fx_post_code(s, cid, pos, rot);
 }
}

void tf_fx_sound_on_kaihou(struct tf_state *s, unsigned mv)
{
 if (!s || !s->owner || !mv) return;
 uint8_t *p = s->owner;
 unsigned fx_id = (mv >= 200u) ? TF_FX_KAIHOU_T2
                : (mv >= 100u) ? TF_FX_KAIHOU_T1
                               : TF_FX_KAIHOU_T0;
 unsigned snd_id = (mv >= 200u) ? TF_CSND_KAIHOU_T2
                 : (mv >= 100u) ? TF_CSND_KAIHOU_T1
                                : TF_CSND_KAIHOU_T0;
 float pos[3], rot[3];
 tf_yaw_offset_pos(p, 0xffffu, 0, 80, 120, 0, pos, rot);
 tf_fx_post_code(s, fx_id, pos, rot);
 if (mv >= 200u) {
  pos[1] = MS_GROUND_Y(p);
  tf_fx_post_code(s, TF_FX_KAIHOU_AFTER, pos, rot);
 }
 tf_snd_post_code(p, snd_id, "kaihou");
}

/* Existing hook 0x1802cc (ms_local_hit_sound): Tonfa blunt hit tiers 2/3/4 ->
 * we11 cues 544/545/546 + native aux elemental/status branch 0x180c84. */
int tf_local_hit_sound_c(uint32_t *regs)
{
 uint8_t *hit = (uint8_t *)(uintptr_t)regs[R2];
 if (!hit) return 0;
 uint8_t *p = FIELD(uint8_t *, hit, 0x70);
 if (!p || wp_hunter_kind(p) != WP_TONFA || !wp_tf_find(p)) return 0;
 unsigned tier = hit[6], kind = hit[0x55];
 if (kind > 2u || tier < 2u || tier > 4u || !regs[R3]) return 0;
 unsigned idx = tier - 2u;
 unsigned req = tf_code_sounds[TF_CSND_HIT_LIGHT + idx].gu_req;
 if (!ms_sound_post_at(p, 4u, req, (const float *)(uintptr_t)regs[R3])) {
  if (g_tf_fx_sound.snd_res_null_drops != 0xffffffffu) g_tf_fx_sound.snd_res_null_drops++;
  return 0;
 }
 if (g_tf_fx_sound.hit_snd_posted[idx] != 0xffffffffu) g_tf_fx_sound.hit_snd_posted[idx]++;
 g_tf_fx_sound.last_snd_req = req;
 tf_snd_log("hit", req, tier, (int)kind);
 typedef void (*aux_t)(void *, void *, void *, const float *);
 FN(aux_t, 0x180c84)((void *)(uintptr_t)regs[R0], (void *)(uintptr_t)regs[R1], hit,
                     (const float *)(uintptr_t)regs[R3]);
 return 1;
}

void tf_fx_sound_init(void)
{
 tf_register(22u, tf_fx_cb22);
 tf_register(TF_FX_SOUND_HUD, tf_fx_cb32);
}

#else /* default & smoke builds: completely inert */
void tf_fx_sound_init(void) {}
void tf_fx_sound_release(struct tf_state *s) { (void)s; }
void tf_fx_sound_on_arm(struct tf_state *s, unsigned hit) { (void)s; (void)hit; }
void tf_fx_sound_on_kaihou(struct tf_state *s, unsigned mv) { (void)s; (void)mv; }
int tf_local_hit_sound_c(uint32_t *regs) { (void)regs; return 0; }
void *tf_fx_post_code(struct tf_state *s, unsigned code_id, const float *pos, const float *rot_deg)
{ (void)s; (void)code_id; (void)pos; (void)rot_deg; return 0; }
void *tf_fx_post_ryuki(struct tf_state *s, unsigned kind, const float *pos)
{ (void)s; (void)kind; (void)pos; return 0; }
#endif
