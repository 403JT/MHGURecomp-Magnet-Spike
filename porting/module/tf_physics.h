/* S: explicit native seams. No floor cache is treated as collision validity. */
#pragma once
#include "tf_air.h"
struct tf_state;
enum tf_physics_missing { TF_PHYS_ENV,TF_PHYS_GUARD,TF_PHYS_ARMOR,TF_PHYS_REGEN,
 TF_PHYS_EVADE_CONTACT,TF_PHYS_WALL,TF_PHYS_RYUKI,TF_PHYS_MOVE,TF_PHYS_SMOKE,TF_PHYS_COUNT };
enum tf_physics_smoke_domain { TF_SMOKE_ENTRY,TF_SMOKE_CALLBACK,TF_SMOKE_MOVE,
 TF_SMOKE_CONTACT,TF_SMOKE_EVADED,TF_SMOKE_ARM,TF_SMOKE_ENV,TF_SMOKE_COUNT };
/* Separate counters preserve W14a's existing g_tf_smoke layout. */
unsigned tf_physics_smoke_gate(struct tf_state *,unsigned);
#ifdef WP_TF_SMOKE_TEST
extern uint32_t g_tf_physics_smoke[TF_SMOKE_COUNT];
#endif
enum tf_environment_valid { TF_ENV_FLOOR=1,TF_ENV_WALL=2,TF_ENV_COLLISION=4,TF_ENV_ROOT=8,TF_ENV_ALL=15 };
typedef struct {
 float position[3],floor;
 unsigned valid,grounded,wall_takeoff,bounceable;
 uint32_t generation;
 const void *owner;
} TfEnvironment;
typedef struct {
 TfAir air;
 uint32_t missing[TF_PHYS_COUNT],evade_serial,evade_generation;
 float armor_written,regen_written;
 uint8_t contact,bounceable,has_evade_serial,armor_owned,regen_owned;
 uint8_t area_valid,last_area,abort_fall_native,entry_skip;
 /* Source-only extension seam. Base GU has no Drawing Arts/SR level. */
 uint8_t drawing_arts,drawing_eligible,weapon_level;
} TfPhysics;
typedef struct {
 int (*sample)(struct tf_state *,TfEnvironment *);
 int (*move)(struct tf_state *,const float local[3]);
 int (*wall)(struct tf_state *);
 int (*armor)(struct tf_state *,float source_ticks);
 int (*regen_pause)(struct tf_state *);
 int (*ryuki)(struct tf_state *);
} TfPhysicsHost;
void tf_physics_bind(const TfPhysicsHost *);
void tf_physics_init(void);
void tf_physics_reset(TfPhysics *);
int tf_physics_allow(struct tf_state *,unsigned group,unsigned action);
int tf_physics_environment(struct tf_state *,TfEnvironment *);
int tf_physics_move(struct tf_state *,const float local[3]);
int tf_physics_extra(struct tf_state *);
int tf_physics_callback(struct tf_state *,unsigned,unsigned,const void *);
void tf_physics_arm(struct tf_state *);
/* Call only after accepted/deduplicated source contact; no pointer fallback. */
int tf_physics_contact(struct tf_state *,uint32_t generation,unsigned bounceable);
int tf_physics_evaded(struct tf_state *,uint32_t generation,uint32_t collision_serial,unsigned power,unsigned ex_success);
void tf_physics_miss(struct tf_state *,unsigned);
void tf_physics_safe_abort(struct tf_state *);
