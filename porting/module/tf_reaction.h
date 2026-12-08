#pragma once
#include <stdint.h>
/* MHF reaction eligibility inputs, 10a00170 /113331d0 /10a41980.
 * A native adapter must translate a verified reaction family, never pass a GU
 * action number as source_motion. Return -1 for a closed guard. */
struct tf_reaction_sample {
 uint16_t source_motion,queued_start,caller_target;
 uint8_t drawn,motion_loaded,blending,input_eligible,step_pressed;
 uint8_t remote,remote_step_down,remote_alternate,low_only;
 float frame,height,floor,stamina,evade_cost;
};
int tf_reaction_motion(const struct tf_reaction_sample *);
int tf_reaction_target(const struct tf_reaction_sample *);
