/* C: DLL11338670..113420e0, ERRATA2. Source ticks, cm; no GU fields. */
#pragma once
#include <stdint.h>
typedef struct {
 float v[3],a[3],anchor[3],ceiling,ceiling_v;
 uint32_t generation;
 uint16_t action;
 uint8_t phase,subphase,bounces,switches,anchored,pull_down,armed;
} TfAir;
typedef struct {
 unsigned action,motion,blending,loaded,looping,airborne_skill,contact,bounceable,grounded,wall_takeoff,landing_allowed;
 float frame,loop_start,position[3],floor;
} TfAirSample;
typedef struct { float delta[3]; unsigned target,wall,ryuki_contact; } TfAirResult;
void tf_air_reset(TfAir *);
void tf_air_ground(TfAir *,const float position[3]);
void tf_air_integrate(float delta[3],float velocity[3],const float acceleration[3],float gu_dt);
unsigned tf_air_action(unsigned);
void tf_air_arm(TfAir *);
void tf_air_update(TfAir *,const TfAirSample *,TfAirResult *);
/* C: ceiling tick follows movement. world_position is already yaw transformed. */
void tf_air_ceiling(TfAir *,float world_position[3],float floor,unsigned grounded);
