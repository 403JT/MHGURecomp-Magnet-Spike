#pragma once
#include "tf_reaction.h"
struct tf_state;
/* A family mapping is published only with source/GUI byte evidence. No table
 * is enabled by default; GU action/motion numbers never become MHF IDs. */
struct tf_reaction_family {
 uint16_t gu_group,gu_action,gu_motion,source_motion,caller_target;
 uint8_t low_only;
};
/* Native sampling is supplied by the verified reaction producer (W7b); a
 * generic hunter callback does not imply loaded/queued/blend equivalence. */
struct tf_native_reaction_observation {
 uint16_t gu_group,gu_action,gu_motion,queued_start;
 uint8_t drawn,motion_loaded,blending,input_eligible,step_pressed;
 uint8_t remote,remote_step_down,remote_alternate;
 float frame,height,floor;
};
int tf_bind_reaction_families(const struct tf_reaction_family *,unsigned);
int tf_native_reaction_target(struct tf_state *,const struct tf_native_reaction_observation *);
