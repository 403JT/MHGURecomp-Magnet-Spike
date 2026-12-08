/* Source group-0 controllers. Numbers here are MHF IDs, never GU actions. */
#pragma once
#include <stdint.h>
struct tf_state;
enum tf_common_op { TF_COMMON_LOAD=0x10000,TF_COMMON_MOVE,TF_COMMON_COST,
 TF_COMMON_IFRAME,TF_COMMON_DRAW,TF_COMMON_FALL,TF_COMMON_REGEN_PAUSE,TF_COMMON_WALL,TF_COMMON_REACTION_UNMAPPED,
 TF_COMMON_DODGE_COST,TF_COMMON_GUARD_FINISH };
enum tf_root_owner { TF_ROOT_NATIVE_MOTION=1,TF_ROOT_SOURCE_PHYSICS=2 };
struct tf_common_motion { uint16_t source,blend; uint8_t root_owner; };
struct tf_common_move { float x,y,z; uint8_t root_owner; };
struct tf_common_state {
 int16_t buffered; uint16_t ticks;
 uint8_t active,extender,grounded,rising,wall_takeoff,environment_valid;
 float runner_scale;
 /* Replaceable floor/wall samples, not reinterpretations of GU action IDs. */
 float floor,height,velocity[3],acceleration[3];
};
int tf_common_start(struct tf_state *,unsigned);
int tf_common_pass(struct tf_state *,uint32_t,unsigned);
int tf_common_is_action(unsigned);
int tf_ground_class(uint16_t);
int tf_second_side(uint16_t,unsigned,unsigned);
void tf_direction_source(struct tf_state *,uint16_t,unsigned);
/* Explicit alignment adapter. Pending live cardinal traces select handedness.
 * No default sign/origin is asserted to match Frontier. */
int tf_direction_from_gu(struct tf_state *,uint16_t,uint16_t,int,unsigned);
int tf_common_select(struct tf_state *,uint32_t,unsigned,unsigned);
