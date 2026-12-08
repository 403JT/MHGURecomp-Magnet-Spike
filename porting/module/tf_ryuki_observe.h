/* W25 internal solo observation only; no native burst/status/proc delivery. */
#pragma once
#include "tf_engine.h"
void tf_ryuki_observe_init(void);
void tf_ryuki_observe_clock(struct tf_state *,float gu_frames);
void tf_ryuki_observe_arm(struct tf_state *,unsigned,unsigned,const TfEvent *);
void tf_ryuki_observe_native(unsigned,const uint32_t *,const uint32_t *);
void tf_ryuki_observe_finisher_contact(struct tf_state *,unsigned,unsigned,uint32_t,uint32_t,uint16_t);
void tf_ryuki_observe_destroy(uint32_t);
extern volatile uint32_t g_tf_ryuki_observe[576];
