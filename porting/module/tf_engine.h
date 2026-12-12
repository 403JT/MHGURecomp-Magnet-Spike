/* Tonfa VM boundary. Source motion frames are 60 Hz; timers are MHF ticks.
 * No MS engine/state dependency. GPL-3.0-or-later. */
#pragma once
#include <stdint.h>
#include "tf_common.h"
#include "tf_gauges.h"
#include "tf_skills.h"
#include "tf_charge.h"
#include "tf_physics.h"
#include "tf_hand.h"
#include "tf_guard_controller.h"
#define TF_ACTION_COUNT 153
#define TF_EVENT_WORD_CAP 4
#define TF_CANCEL_CAP 16
#define TF_COMMAND_CAP 48
typedef struct { uint16_t step,frame,loop; int8_t condition_raw; uint8_t kind; } TfTime;
typedef struct { uint16_t kind,motion,start_frame,blend,frame,loops; } TfStep;
typedef struct { TfTime time; uint16_t id,param,hit_ref,index; } TfEvent;
typedef struct { TfTime buffer_open,buffer_close,go_open,go_close; uint16_t priority,input,condition,next,row_id,pair; } TfCancel;
typedef struct { uint16_t step0,nsteps,event0,nevents,cancel0,ncancels,extras,reachability; } TfAction;
typedef struct { uint16_t input,condition; } TfPair;
typedef struct { uint16_t action,step,style,row0,nrows; } TfCommandTable;
typedef struct { uint16_t row_id,cancel_row,pre_frame,flags; } TfCommandRow;
extern const TfAction tf_actions[];
extern const TfStep tf_steps[];
extern const TfEvent tf_events[];
extern const TfCancel tf_cancels[];
extern const TfPair tf_pairs[];
extern const TfCommandTable tf_command_tables[];
extern const TfCommandRow tf_command_rows[];
/* 0..22 are the source events. Each later package registers its own domain.
 * Callback returns 1 when serviced. Missing callbacks count, never disappear.
 * A callback may start/interrupt an action; every caller checks generation. */
enum tf_hook { TF_EXTRA=23,TF_MOTION,TF_FINISH,TF_CLEANUP,TF_TICK,
 TF_CONTACT,TF_GUARDED,TF_INVULN,TF_PARTS,TF_FX_SOUND_HUD,TF_FAULT,TF_SAMPLE,TF_COMMON,TF_HOOK_COUNT };
struct tf_state;
typedef int (*tf_callback)(struct tf_state *,unsigned,unsigned,const void *);
struct tf_sample { float frame; int32_t counter; uint16_t step,loop; uint8_t active,stall,counter_valid,ended; };
struct tf_direction { uint16_t angle; uint8_t stick; int8_t ground_class; int16_t second_side; uint8_t source_valid; };
struct tf_pad { uint32_t held,trig,combo,r_option; uint16_t angle,magnitude; uint8_t drawn,eligible; };
struct tf_history { uint16_t angle; uint8_t magnitude,phase; int16_t timer; };
struct tf_owned { const uint8_t *resource; uint32_t shape,generation; uint16_t hit; uint8_t active;
 uint8_t packed,buff,artillery; int8_t focus; uint16_t source_mv,source_ko;
 uint8_t kick,sharpness,sharp_spent; uint16_t base_elem; uint8_t elem_scale,no_neg_crit; };
struct tf_contact_seen { uint32_t gen,mon; uint16_t stamp; uint8_t slot,used; };
/* P208-counter.md: queue k=0, first load/update k=1, motion BEFORE action.
 * Source speed is frames per MHF tick (normally 2), independent of GU fps. */
typedef struct {
 float frame,start_frame,end_frame,loop_start;
 int32_t blend_rem;
 uint16_t step_idx,loop_count,blend;
 uint8_t motion_loaded,is_blending,is_looping,ended;
} TfMotionClock;
struct tf_state {
 uint8_t *owner;
 uint32_t generation,events[TF_EVENT_WORD_CAP],missed[TF_HOOK_COUNT],reported[2],pending;
 uint16_t action,cursor,group; int16_t buffered;
 uint8_t windows[TF_CANCEL_CAP],mode,ex_armed,drawn,air,land_end,armor_keep,iframe_keep,gp,guard,left,right;
 uint8_t launch_pending,air_lifted,kenbu,enabled,fault,post44_step;
 /* Timers/evasion_bonus are MHF ticks; stamina/evade_cost are MHF units. */
 float armor,iframe,resonance,stamina,ex,evade_cost,evasion_bonus,clock,dash_remainder;
 uint32_t logical;
 uint32_t logical_pending;
 float source_remainder;
 TfMotionClock motion;
 struct tf_sample sample;
 struct tf_direction direction;
 struct tf_history history[3];
 struct tf_owned owned[2];
 struct tf_contact_seen contact_seen[4];
 uint8_t arm_slot,contact_cursor;
 struct tf_common_state common;
 /* W7a: existing pool embeds mechanics state; no second owner pool. */
 TfGauges gauges; TfSkills skills; TfCharge charge;
 TfPhysics physics;
 /* W3r: per-hunter aux weapon controller state; no second owner pool. */
 TfHandState hand;
 TfGuardController guard_controller;
};
void tf_register(unsigned,tf_callback);
typedef int (*tf_entry_gate)(struct tf_state *,unsigned group,unsigned action);
void tf_set_entry_gate(tf_entry_gate);
int tf_can_start(struct tf_state *,unsigned,unsigned);
void tf_set_host(tf_callback);
int tf_notify(struct tf_state *,unsigned,unsigned,const void *);
void tf_reset(struct tf_state *,uint8_t *);
void tf_interrupt(struct tf_state *);
int tf_start(struct tf_state *,unsigned);
int tf_dispatch(struct tf_state *,unsigned);
int tf_reached(const TfTime *,const struct tf_sample *);
int tf_step_pass(struct tf_state *);
int tf_fire_events(struct tf_state *);
int tf_condition(const struct tf_state *,unsigned);
int tf_cancel_pass(struct tf_state *,uint32_t,unsigned);
int tf_visit(struct tf_state *,float,uint32_t,unsigned,unsigned);
void tf_timers(struct tf_state *,float);
void tf_clock_queue(TfMotionClock *,unsigned,unsigned,float,float,float,unsigned);
void tf_clock_tick(TfMotionClock *,float,unsigned);
void tf_clock_sample(struct tf_state *);
unsigned tf_source_advance(struct tf_state *,float,uint32_t,unsigned,float,unsigned);
uint32_t tf_translate(const struct tf_pad *);
int tf_dash_tick(struct tf_state *,const struct tf_pad *,float);
int tf_landing(struct tf_state *,unsigned,unsigned);
const TfCommandTable *tf_table(unsigned,unsigned,unsigned);
unsigned tf_common_table(unsigned,unsigned,unsigned,unsigned);
void tf_indirect(unsigned,unsigned,unsigned,unsigned,uint16_t out[3]);
/* Native layer uses the same five-owner pool; never allocates a second pool. */
struct tf_state *wp_tf_find(uint8_t *);
struct tf_state *wp_tf_of(uint8_t *);
void tf_native_release(struct tf_state *,int);
uint32_t tf_native_slot(unsigned);
int tf_motion_c(uint32_t *);
int tf_cancel_c(uint32_t *,unsigned);
int tf_attack_live_c(uint32_t *);
/* W4 registers verified bank-5 descriptors. No guessed source->GU slot map. */
struct tf_motion { uint16_t source,slot; float length,loop_start; unsigned looping; };
int tf_bind_motions(const struct tf_motion *,unsigned);
void tf_native_init(void);
int tf_claim_attack(struct tf_state *,unsigned,unsigned);
