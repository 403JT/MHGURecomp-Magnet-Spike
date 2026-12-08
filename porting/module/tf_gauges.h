/* Source timers are 30Hz ticks; motion frames are 60Hz. */
#pragma once
#include <stdint.h>
typedef struct tf_gauges {
 int32_t combo,ex,combo_timer,combo_max,combo_display,ex_display;
 uint32_t action_generation,quest;
 uint16_t kyomei,kyomei_max,buff,pulse;
 uint8_t pause,fill_enabled,mode,packed,left,right,kenbu_hits,kenbu_swing;
 float remainder;
} TfGauges;
typedef struct {
 uint16_t action,motion; uint8_t group,drawn,air; int8_t focus;
} TfGaugeSample;
void tf_gauge_reset(TfGauges *,uint32_t quest);
unsigned tf_gauge_bars(const TfGauges *);
void tf_gauge_sync(TfGauges *);
int tf_gauge_fill(TfGauges *,int fill,unsigned evade,int focus);
int tf_gauge_hit_fill(unsigned active_count,unsigned hit_hz,unsigned sum_hz,unsigned bonus,unsigned mode);
int tf_gauge_evade_fill(unsigned attack_power);
unsigned tf_gauge_decay(const TfGaugeSample *);
void tf_gauge_tick(TfGauges *,float source_ticks,const TfGaugeSample *);
int tf_gauge_spend(TfGauges *,unsigned points);
void tf_gauge_kyomei(TfGauges *,unsigned parts);
void tf_gauge_buff(TfGauges *);
void tf_gauge_wipe(TfGauges *);
void tf_gauge_mode(TfGauges *,unsigned);
void tf_gauge_pile(TfGauges *,unsigned side,unsigned state);
float tf_gauge_reach(unsigned set,unsigned mode);
int tf_combo_raw(int raw,unsigned bars);
int tf_ex_buff_value(int base,unsigned active);
struct tf_state;
const TfGauges *tf_gauge_view(const struct tf_state *);
void tf_gauges_register(void);
