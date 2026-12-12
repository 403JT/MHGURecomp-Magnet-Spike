/* W27 (W10b): Tonfa runtime effects and sounds (combat build only).
 * Bound to W10a assets (tf_fxposts.inc, tf_sound_data.inc, tf01.arc, mat_b/mat_i.arc).
 * Default, smoke, and Magnet Spike builds stay completely unchanged.
 * GPL-3.0-or-later. */
#ifndef TF_FX_SOUND_H
#define TF_FX_SOUND_H
#include <stdint.h>

struct tf_state;

struct tf_fx_sound_stats {
 uint32_t cb32_ticks;
 uint32_t cb22_handled;
 uint32_t motion_fx_posted;
 uint32_t code_fx_posted;
 uint32_t persistent_aura_started;
 uint32_t deferred_kills_queued;
 uint32_t deferred_kills_completed;
 uint32_t proxy_cap_drops;
 uint32_t pel_null_drops;
 uint32_t motion_snd_posted;
 uint32_t model_bank_skipped;
 uint32_t cond_snd_skipped;
 uint32_t code_snd_posted;
 uint32_t hit_snd_posted[3];
 uint32_t hitstop_replays_blocked;
 uint32_t snd_res_null_drops;
 uint32_t last_pel_id;
 uint32_t last_snd_req;
 uint32_t fx_logged;
 uint32_t snd_logged;
 uint32_t fx_tracked;
 uint32_t fx_track_moves;
 uint32_t fx_track_dropped;
};

extern struct tf_fx_sound_stats g_tf_fx_sound;

void tf_fx_sound_init(void);
void tf_fx_sound_release(struct tf_state *s);
void tf_fx_sound_on_arm(struct tf_state *s, unsigned hit);
void tf_fx_sound_on_kaihou(struct tf_state *s, unsigned mv);
int tf_local_hit_sound_c(uint32_t *regs);

/* Exposed code-effect poster for future monster-side callers (W25 Ryuki FX 32..46).
 * Enforces area-stamping, proxy-cap budget, and Decision 33 (no proc-8). */
void *tf_fx_post_code(struct tf_state *s, unsigned code_id, const float *pos, const float *rot_deg);

/* VFX3: Ryuki monster-side effects (FX 32..46). `kind` is a TF_FXR_* value and `pos` the world position on the monster
 * (required: these are world posts). Returns the first proxy handle, or NULL when nothing was posted. */
enum {
 TF_FXR_HIT_GREEN, TF_FXR_HIT_YELLOW, TF_FXR_HIT_RED, TF_FXR_FINISHER, TF_FXR_READY, TF_FXR_LOCKON,
 TF_FXR_COUNTDOWN, TF_FXR_DETONATE, TF_FXR_HEAD_BURST, TF_FXR_HEAD_AURA, TF_FXR_BODY_BURST, TF_FXR_BODY_AURA,
 TF_FXR_TAIL_BURST, TF_FXR_TAIL_DRIP, TF_FXR_TAIL_SPLASH, TF_FXR_COUNT
};
void *tf_fx_post_ryuki(struct tf_state *s, unsigned kind, const float *pos);

#endif /* TF_FX_SOUND_H */
