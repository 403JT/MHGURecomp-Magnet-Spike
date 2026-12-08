/* W16b: Tonfa combat bring-up adapters (arm, live weapon pose, sample, contact)
 * and --tonfa-combat-test ground X/A + Mode Switch allowlist/diagnostics.
 * Zero new hooks; Magnet Spike and native hunters untouched. GPL-3.0-or-later. */
#pragma once
#include <stdint.h>
#include "tf_engine.h"

struct tf_combat_stats {
 uint32_t arms_total, arms_rejected;
 uint32_t contacts_accepted, contacts_deduped, contacts_non_monster;
 uint32_t custom_sharp_applied;
 uint32_t pose_weapon_hits, pose_body_native, pose_fallbacks;
 uint32_t root_gated[11], indirect_gated[9], action_gated, gp_narrowed;
 uint32_t logged_arms[5], logged_roots, logged_indirects, logged_actions[5];
 uint32_t logged_contacts, logged_misc;
 uint32_t steps_started, ex_evades_spent;
 uint32_t armor_sets, armor_clears, regen_pauses, dashes_started;
 uint32_t env_samples, env_invalid, env_moves, env_wall_hits, env_floor_clamps;
 uint32_t env_aborts, env_wall_gated, jumps_started, falls_started, moving_draws;
 uint32_t air_contacts_bounceable, air_bounces_triggered, air_indirect_52;
 uint32_t kenbu_entries, kenbu_hits_large, kenbu_hits_small;
 uint32_t kaihou_entries, kaihou_booms_gated, kaihou_last_boom_mv;
 uint32_t evade_obs_calls, evade_geom_hits, evade_rewarded, evade_ex_buffs, evade_deduped;
 uint32_t ukemi_started, ukemi_rejected;
};
extern struct tf_combat_stats g_tf_combat;

void tf_combat_init(void);
void tf_combat_note_body_pose(void);
void tf_combat_note_pose_fallback(uint32_t action, uint32_t bone);
void tf_evade_contact_c(uint32_t *r, const uint32_t *orig_sp);
void tf_combat_ukemi_tick(struct tf_state *s);

#ifdef WP_TF_COMBAT_TEST
/* W29 (MP2): 1 iff state belongs to a live GU remote hunter (MS_IS_LOCAL == 0).
 * Hostless offline unit tests (s->owner == NULL) stay local (0). */
static inline int tf_owner_remote(const struct tf_state *s)
{
 return s && s->owner && !((*(const uint32_t *)(s->owner + 0x13ccu)) & 1u);
}
int tf_combat_root_allowed(unsigned root_idx);
int tf_combat_action_allowed(unsigned action);
int tf_combat_common_allowed(unsigned action);
int tf_combat_dispatch_allowed(unsigned tag);
int tf_combat_gu_action_allowed(unsigned gu_action);
void tf_combat_log_gated_root(unsigned root_idx, uint32_t logical);
void tf_combat_log_gated_action(unsigned action);
void tf_combat_log_step(unsigned action, float stamina, float iframe);
void tf_combat_log_ex_spend(unsigned action, int ex_after);
void tf_combat_log_dash(unsigned action, float stamina);
void tf_combat_indirect_gate(unsigned k, uint16_t row[3]);
#endif
