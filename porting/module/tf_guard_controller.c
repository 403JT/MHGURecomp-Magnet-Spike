/* W22b: source10a46e80 ->109ff6e0/10a0a760/10a024a0/10a0a0f0.
 * The motions are existing W4 source-bank conversions, not GU recoil IDs. */
#include "ms.h"
#include "tf_engine.h"
#include "tf_guard_controller.h"
#ifdef WP_TF_COMBAT_TEST
#include "tf_combat.h"
#endif
int tf_guard_controller_action(unsigned a){return a==3||a==10||a==11||a==12||a==8;}
static int queue(struct tf_state *s,unsigned a)
{
 unsigned mot=a==10?1451:a==11?1450:a==12?1006:a==3?1005:1007,blend=a==10||a==11?0:2;
 s->action=a;s->guard_controller.counter=-(int)(blend/2);
 s->sample=(struct tf_sample){0};s->buffered=-1;s->logical_pending=0;
 struct tf_common_motion d={mot,blend,TF_ROOT_NATIVE_MOTION};
 uint32_t gen=s->generation;
 if(!tf_notify(s,TF_COMMON,TF_COMMON_LOAD,&d)){
  if(s->generation==gen)tf_interrupt(s);return 0;
 }
 if(s->generation!=gen)return 0;
 /*113339a0: group2 actions10,11,12 use cmd2 on both hands; release8
  * follows the drawn-hand cmd1 path. Native guarding bits are not proxies. */
 tf_hand_event(s,0,a==8?1:2);tf_hand_event(s,1,a==8?1:2);
 return 1;
}
int tf_guard_begin(struct tf_state *s)
{
 if(!tf_can_start(s,2,3))return 0;
 uint32_t gen=s->generation+1;tf_interrupt(s);if(s->generation!=gen)return 0;
 s->enabled=1;s->group=2;s->air=s->land_end=s->air_lifted=0;s->source_remainder=0;
 return queue(s,3);
}
int tf_guard_recoil(struct tf_state *s,unsigned tier)
{
 if(tier!=1&&tier!=2)return 0;
 unsigned a=tier==1?11:10;if(!tf_can_start(s,2,a))return 0;
 uint32_t gen=s->generation+1;tf_interrupt(s);if(s->generation!=gen)return 0;
 s->enabled=1;s->group=2;s->air=s->land_end=s->air_lifted=0;s->source_remainder=0;
 return queue(s,a);
}
float tf_guard_recoil_delta(float f,unsigned blending)
{
 if(!blending&&f>=94.0f)return 0;
 /* Preserve the source float32 argument calculation before cos. */
 float x=f*0.010638297535479069f;x*=90.0f;x*=6.2831854820251465f;x*=0.0027777778450399637f;
 return -18.0f*cosf_gu(x);
}
static int finish(struct tf_state *s,unsigned blend)
{
 tf_interrupt(s);s->group=0;s->action=0;
 return tf_notify(s,TF_COMMON,TF_COMMON_GUARD_FINISH,&blend);
}
int tf_guard_pass(struct tf_state *s,uint32_t logical,unsigned held)
{
 if(!s->enabled||s->group!=2||!tf_guard_controller_action(s->action)||!s->sample.active)return -1;
 /*10a72ed0 adds TWO per MHF tick (not one); init = start -abs(blend/2).
  * It is independent of motion speed; the shared source clock owns hitstop. */
 s->guard_controller.counter+=2;
 if(s->guard_controller.counter>99999)s->guard_controller.counter=10000;
 unsigned a=s->action;uint32_t gen=s->generation;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): remote held guard replays intro 1005 -> loop 1006 without
  * local pad release (!held -> 8), cancel dispatch, or local recoil physics. */
 if(tf_owner_remote(s)){
  if(a==3&&s->sample.ended){
   struct tf_common_motion d={1006,2,TF_ROOT_NATIVE_MOTION};
   if(!tf_notify(s,TF_COMMON,TF_COMMON_LOAD,&d)||s->generation!=gen)return -1;
  }
  return 0;
 }
#endif
 if(a==10){
  float delta[3]={0,0,tf_guard_recoil_delta(s->sample.frame,s->sample.stall)};
  if(delta[2]&&!tf_physics_move(s,delta)){
   if(s->generation==gen)tf_physics_safe_abort(s);return -1;
  }
  if(s->generation!=gen)return -1;
  if(s->sample.ended)return finish(s,10);
 }else if(a==11){if(s->sample.ended)return queue(s,12);}
 else if(a==8){if(s->sample.ended)return finish(s,2);}
 else {
  if(a==3&&s->sample.ended){
   /* Source10a024a0: intro1005 -> loop1006, SAME action/counter. */
   struct tf_common_motion d={1006,2,TF_ROOT_NATIVE_MOTION};
   if(!tf_notify(s,TF_COMMON,TF_COMMON_LOAD,&d)||s->generation!=gen)return -1;
  }
  /* Strict >18; no roll/Step or held-R restart is present in1132c790. */
  if(s->guard_controller.counter>18&&!held)return queue(s,8);
  const uint32_t mask=(1u<<19)|(1u<<18)|(1u<<1)|(1u<<2)|(1u<<3)|(1u<<5)|(1u<<6)|(1u<<7)|(1u<<11);
  int target=tf_common_select(s,logical&mask,0,0);
  if(target>=0)return tf_dispatch(s,(unsigned)target);
 }
 return 0;
}
