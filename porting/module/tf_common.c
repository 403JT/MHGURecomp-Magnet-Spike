/* Own controllers for source group0. All windows are source motion frames.
 * Evidence: w6/continuation/source-common-bytes.md (DLL cbfcafb7...). */
#include "tf_engine.h"
#include "tf_physics.h"
#ifdef WP_TF_COMBAT_TEST
#include "tf_combat.h"
#endif
static int step(unsigned a){return (a>=107&&a<=110)||(a>=126&&a<=129);}
static unsigned step_index(unsigned a){return a>=126?a-126:a-107;}
static int fall(struct tf_state *,uint32_t);
int tf_common_is_action(unsigned a){return step(a)||a==200||a==201||a==202||a==9;}
static int finish(struct tf_state *s,unsigned target)
{
 tf_interrupt(s);s->group=0;s->action=target;s->post44_step=0;tf_notify(s,TF_FINISH,target,0);return 1;
}
static int route(struct tf_state *s,unsigned target)
{
 return target==200||step(target)?tf_common_start(s,target):tf_dispatch(s,target);
}
static int notify(struct tf_state *s,unsigned op,const void *data)
{return tf_notify(s,TF_COMMON,op,data);}
int tf_common_start(struct tf_state *s,unsigned a)
{
 if(!tf_common_is_action(a))return 0;
 if(a==9&&!s->drawn)return 0; /* E4: sheathed falls stay native. */
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): owner client already validated stamina before netPlAction. */
 int remote=tf_owner_remote(s);
 if(step(a)&&!remote&&s->stamina<s->evade_cost)return 0;
#else
 if(step(a)&&s->stamina<s->evade_cost)return 0; /* Frontier 0x11328431: Step requires stamina >= evade_cost. */
#endif
 if(!tf_can_start(s,0,a))return 0;
 uint8_t keep_post44=(a>=107u&&a<=110u)?s->post44_step:0u;
 uint32_t gen=s->generation+1;tf_interrupt(s);if(s->generation!=gen)return 0;
 s->group=0;s->action=a;s->enabled=1;s->post44_step=keep_post44;s->common.active=1;s->common.buffered=-1;s->common.ticks=0;
 if(a!=9){s->air=0;s->land_end=0;}
 unsigned mot=0,blend=2,owner=TF_ROOT_NATIVE_MOTION;
 if(step(a)){
  static const uint16_t motions[]={1011,1014,1012,1013};mot=motions[step_index(a)];
#ifdef WP_TF_COMBAT_TEST
  if(!remote){
#endif
  /* 109d80c0: cost and i-frames happen once, on entry. */
  float cost=s->evade_cost;s->stamina=s->stamina>cost?s->stamina-cost:0;
  notify(s,TF_COMMON_DODGE_COST,&cost);if(s->generation!=gen)return 1;
  /* Same unit as core event14: evasion_bonus is MHF ticks. The GU skill
   * bridge converts +8/+12/-6 GU frames to +4/+6/-3 ticks exactly once. */
  float frames=2*(7+s->evasion_bonus);s->iframe=frames*0.5f;
  notify(s,TF_COMMON_IFRAME,&frames);if(s->generation!=gen)return 1;
#ifdef WP_TF_COMBAT_TEST
  tf_combat_log_step(a,s->stamina,frames);
  }
#endif
 }else if(a==200){mot=1008;s->armor=2;}
 else if(a==201)mot=1015;
 else if(a==202){mot=1010;blend=4;s->drawn=0;notify(s,TF_COMMON_DRAW,0);}
 else{
  /* 109fdb40 case9 ->109bff60(param2=1), drawn path motion1445.
   * edi=(weapon11 && drawn):109c0054 JE selects15 only when edi==0.
   * Source physics owns translation; never also apply animation root. */
  mot=1445;blend=8;owner=TF_ROOT_SOURCE_PHYSICS;s->air=1;
  s->common.velocity[0]=0;s->common.velocity[1]=-10;s->common.velocity[2]=5;
  s->common.acceleration[0]=0;s->common.acceleration[1]=-8.0f/11.0f;s->common.acceleration[2]=0;
 }
 if(s->generation!=gen)return 1;
 struct tf_common_motion desc={mot,blend,owner};
 /* LOAD must bind a verified descriptor and queue TfMotionClock. A missing
  * binding remains counted and cannot silently become a native GS action. */
 s->sample.active=0;s->sample.frame=0;s->sample.step=s->sample.loop=0;
 tf_clock_queue(&s->motion,0,blend,0,0,0,0);
 int loaded=notify(s,TF_COMMON_LOAD,&desc);
 if(s->generation!=gen)return 1;
 if(!loaded){tf_interrupt(s);return 0;}
 if(a==200){
#ifdef WP_TF_COMBAT_TEST
  if(!remote){
#endif
  tf_notify(s,11,2,0);if(s->generation!=gen)return 1;
  notify(s,TF_COMMON_REGEN_PAUSE,0);if(s->generation!=gen)return 1;
#ifdef WP_TF_COMBAT_TEST
  }
#endif
 }
#ifdef WP_TF_COMBAT_TEST
 if(a>=200&&a<=202&&!remote)tf_combat_log_dash(a,s->stamina);
#endif
 /* 109bff60 case0 falls through into its physics update after queuing motion.
  * Predicates remain blocked at k0; physics is not a motion predicate. */
 if(a==9)fall(s,0);
 return 1;
}
/* 113289d0 priority filtered by the caller's literal input mask. */
static int select_allowed(int target)
{
#ifdef WP_TF_COMBAT_TEST
 if(target<0)return 0;
 if(target==202)return tf_combat_common_allowed(202u);
 return tf_combat_dispatch_allowed((unsigned)target);
#else
 return target>=0;
#endif
}
int tf_common_select(struct tf_state *s,uint32_t input,unsigned context,unsigned allow_step)
{
 static const uint8_t order[]={19,18,1,2,3,5,6,7,11,8,9,0};
 for(unsigned n=0;n<sizeof order;n++){
  unsigned i=order[n];if(!(input&(1u<<i)))continue;
  int target=-1;
  if(i==0){if(allow_step&&s->stamina>=s->evade_cost)target=context==3?155:153;}
  else if(i==1){if(s->stamina>=s->evade_cost)target=context==3?157:context==2?23:154;}
  else if(i==18||i==19){if(context==3&&i==19)continue;
   if(s->ex<500&&s->resonance<=0)continue;target=i==18?(context==3?162:159):57;}
  else if(i==2)target=context==1?140:context==2?(s->mode==0?2:3):context==3?52:14;
  else if(i==3)target=context==1?49:context==2?1:context==3?(s->mode==0?56:55):19;
  else if(i==5)target=context==3?9:5;
  else if(i==6)target=context==3?143:39;
  else if(i==7)target=context==3?144:35;
  else if(i==11&&context!=3)target=158;
  else if(i==8&&context==0)target=18;
  else if(i==9&&context==2)target=202;
  if(select_allowed(target))return target;
 }
 return -1;
}
static int choose(struct tf_state *s,uint32_t input,unsigned context,unsigned allow_step)
{
 int target=tf_common_select(s,input,context,allow_step);
 if(target<0)return 0;
 if(target==202)return tf_common_start(s,202);
 return route(s,target);
}
static int recovery(struct tf_state *s,uint32_t input,float buffer,float go)
{
 /* 1132e1e0: a pending dash may be replaced; all other accepted inputs latch.
  * Only the execute mask opens at buffer_start; go remains independent. */
 if((s->common.buffered<0||s->common.buffered==158)&&!s->sample.stall&&s->sample.frame>=buffer){
  int next=tf_common_select(s,input,1,0);if(next>=0)s->common.buffered=next;
 }
 if(s->sample.stall||s->sample.frame<go)return 0;
 if(s->common.buffered>=0)return route(s,s->common.buffered);
 if((input&(1u<<0))&&s->action<126&&s->stamina>=s->evade_cost){
  uint16_t a=s->direction.angle;unsigned idx=0;
  if(s->direction.stick){if((uint16_t)(a+0xa000)<=0x4000)idx=1;
   else if((uint16_t)(a+0xe000)<=0x4000)idx=3;
   else if((uint16_t)(a+0x6000)<=0x4000)idx=2;}
  return tf_common_start(s,126+idx);
 }
 return 0;
}
static void extender(struct tf_state *s)
{
 /* 10a5f900: signed distance/end per tick, including blend. These common
  * Steps are distinct from source6/7's 10a5fa00 displacement. */
 if(!s->common.extender)return;
 unsigned a=step_index(s->action);float end=a==0?14:a==1?40:26;
 if(!s->sample.stall&&s->sample.frame>=end)return;
 float v=(a==0||a==2?180.0f:-180.0f)/end;
 struct tf_common_move m={a>=2?v:0,0,a<=1?v:0,TF_ROOT_NATIVE_MOTION};
 notify(s,TF_COMMON_MOVE,&m);
}
/* D118 (bug 2, ledge freeze). Root cause (live trace, INV1 diag build): the fall clamps its
 * descent to the floor sampled BEFORE this tick's forward drift, then the host resamples the
 * floor AFTER the drift. On ground that descends along the drift the new floor is always a
 * little lower again, so height>floor never becomes false and the hunter "skis" down the slope
 * in the fall pose until something interrupts it. Reaching the floor sampled at the start of
 * the tick is the landing. The tick limit and the failed-landing exit below are safety nets:
 * a real drop never lasts this many ticks (>95 m at the source gravity). */
#define TF_FALL_TICK_LIMIT 150u
static int fall(struct tf_state *s,uint32_t input)
{
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): remote Drawn Fall follows netPlPositionQuest/netPlAction; no local physics or landing. */
 if(tf_owner_remote(s))return 0;
#endif
 uint32_t gen=s->generation;
 struct tf_common_state *c=&s->common;
 /* Missing floor/wall samples are an explicit host gate. This callback must
  * update environment_valid/height/floor/wall_takeoff from proven GU probes. */
 notify(s,TF_COMMON_FALL,c);if(s->generation!=gen||!s->enabled||s->group!=0||s->action!=9)return 1;
 if(!c->environment_valid)return 0;
 if(c->ticks>TF_FALL_TICK_LIMIT){tf_physics_safe_abort(s);return 1;}
 for(unsigned i=0;i<3;i++)c->velocity[i]+=c->acceleration[i];
 if(c->velocity[0]<0)c->velocity[0]=0;if(c->velocity[2]<0)c->velocity[2]=0;
 struct tf_common_move m={c->velocity[0],c->velocity[1],c->velocity[2],TF_ROOT_SOURCE_PHYSICS};
 int reached=0;
 if(m.y<0&&c->height+m.y<=c->floor){m.y=c->floor-c->height;reached=1;}
 c->height+=m.y;notify(s,TF_COMMON_MOVE,&m);
 if(s->generation!=gen||!s->enabled||s->group!=0||s->action!=9)return 1;
 /* 1132fd40 only samples while no request is pending; frame0 gate. */
 if(s->common.buffered<0)s->common.buffered=tf_common_select(s,input,3,1);
 if(!s->sample.stall&&s->sample.frame>=0&&s->common.buffered>=0)return route(s,s->common.buffered);
 if(c->velocity[1]>=0)return 0;
 if(c->wall_takeoff){notify(s,TF_COMMON_WALL,c);return 0;}
 if(!reached&&c->height>c->floor)return 0;
 if(c->height<c->floor){
  struct tf_common_move clamp={0,c->floor-c->height,0,TF_ROOT_SOURCE_PHYSICS};
  c->height=c->floor;notify(s,TF_COMMON_MOVE,&clamp);
  if(s->generation!=gen||!s->enabled||s->group!=0||s->action!=9)return 1;
 }
 s->air=0;s->launch_pending=0;
 if(tf_start(s,37))return 1;
 tf_physics_safe_abort(s);return 1;
}
int tf_common_pass(struct tf_state *s,uint32_t input,unsigned guard)
{
 (void)guard;if(!s->enabled||s->group!=0||!s->common.active||!s->sample.active)return 0;
 uint32_t gen=s->generation;unsigned a=s->action;s->common.ticks++;
 if(step(a)){
  /* Source checks motion completion before applying movement or cancels. */
  if(s->sample.ended)return finish(s,0);
#ifdef WP_TF_COMBAT_TEST
  /* W29 (MP2): remote Steps let netPlPositionQuest drive world displacement. */
  if(tf_owner_remote(s))return 0;
#endif
  extender(s);if(s->generation!=gen)return 1;
  return recovery(s,input,step_index(a)==1?10:0,step_index(a)==1?40:30);
 }
 if(a==200){
#ifdef WP_TF_COMBAT_TEST
  /* W29 (MP2): remote Dash 200 loops until owner sends a new netPlAction (no stick/stamina stop). */
  if(tf_owner_remote(s))return 0;
#endif
  s->armor=2;notify(s,TF_COMMON_REGEN_PAUSE,0);if(s->generation!=gen)return 1;
  unsigned grace=!s->sample.stall&&(s->sample.loop||s->sample.frame>=30);
  /* 109bee50 drains0.5 MHF/tick AFTER grace, Runner scales it. */
  if(grace){float cost=0.5f*s->common.runner_scale;s->stamina=s->stamina>cost?s->stamina-cost:0;
   notify(s,TF_COMMON_COST,&cost);if(s->generation!=gen)return 1;}
  if(grace&&(!s->direction.stick||s->stamina<1))return tf_common_start(s,201);
  /* 11333920 is unconditional; ordinary109b99f0 is grace-qualified. */
  if(choose(s,input&(1u<<18),2,0))return 1;
  return grace?choose(s,input,2,1):0;
 }
 if(a==201){
  if(s->sample.ended)return finish(s,0);
  if(!s->sample.stall&&s->sample.frame>=42&&choose(s,input,0,1))return 1;
  return choose(s,input&(1u<<18),0,0);
 }
 if(a==202)return s->sample.ended?finish(s,0):0;
 if(a==9)return fall(s,input);
 return 0;
}
