#pragma once
#include <stdint.h>
#include "tf_gauges.h"
typedef struct { uint32_t last_action,first_target; uint16_t hits[2]; uint8_t phase,wait,paid,entry,active,boom,swing,speed_dirty,boomed[2]; float speed; } TfCharge;
typedef struct { unsigned group,action,motion,loop,blending,active,control_state; float frame,advance,end,loop_start; unsigned looping,ex_armed; } TfChargeSample;
/* Returns 58 for native Kaihou transition,0 otherwise. Boom triggers ONLY on
 * real Kaihou hit 91/114 large-monster contact (0x11203f60). */
unsigned tf_kenbu_action(unsigned action);
void tf_charge_clear_kenbu(TfCharge *);
unsigned tf_charge_update(TfCharge *,TfGauges *,const TfChargeSample *,float speed);
void tf_charge_enter(TfCharge *,unsigned previous,unsigned action);
unsigned tf_kenbu_bucket(TfCharge *,uint32_t mon_id);
void tf_kenbu_contact(TfCharge *,unsigned target);
unsigned tf_kenbu_kaihou_contact(TfCharge *,unsigned bucket);
unsigned tf_kenbu_kaihou_hp(unsigned tier_tag,unsigned weapon_raw);
int tf_kenbu_swing_mv(unsigned swing,unsigned ex_buff);
unsigned tf_kenbu_boom(const TfCharge *);
unsigned tf_kenbu_aura(const TfCharge *);
