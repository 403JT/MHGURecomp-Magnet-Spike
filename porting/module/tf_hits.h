#pragma once
#include <stdint.h>
#include "tf_skills.h"
typedef struct { uint16_t raw_frames,mv,type,shape,ko; uint8_t hitstop,category,finisher,sharpness; int32_t weight; } TfHit;
typedef struct { int32_t mv,ko,weight; uint16_t ticks,frames; uint8_t half,hitstop,finisher,kick,sharpness,element; } TfHitStats;
extern const TfHit tf_hits[117];
int tf_hit_stats(unsigned hit,unsigned packed,unsigned ex_buff,const TfSkills *,TfHitStats *);
int tf_hit_stats_action(unsigned hit,unsigned action,unsigned packed,unsigned ex_buff,const TfSkills *,TfHitStats *);
unsigned tf_hitstop(unsigned base,float effective,unsigned mode,unsigned kick,unsigned *slow);
int tf_balance(unsigned domain,int value); /* BAL2: D100/D103/D104a/D106/D107 */
int tf_balance_action_mv(unsigned action,int value);
int tf_balance_action_mv_mode(unsigned action,unsigned mode,int value);
struct tf_state;
int tf_hit_armed(struct tf_state *,unsigned slot,unsigned hit,const TfHitStats *);
int tf_hits_live_c(uint32_t *);
