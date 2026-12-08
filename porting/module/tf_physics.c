#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_engine.h"
#include "tf_physics.h"
#include "tf_evade.h"
#include "tf_guard.h"
#include "tf_guard_native.h"
#include "tf_mechanics.h"
#include "tf_common_native.h"
#include "tf_combat.h"
static TfPhysicsHost host;
void tf_physics_bind(const TfPhysicsHost *h){host=h?*h:(TfPhysicsHost){0};}
void tf_physics_reset(TfPhysics *p){*p=(TfPhysics){0};tf_air_reset(&p->air);}
void tf_physics_miss(struct tf_state *s,unsigned k)
{if(k<TF_PHYS_COUNT&&s->physics.missing[k]!=0xffffffffu)s->physics.missing[k]++;}
#ifdef WP_TF_SMOKE_TEST
uint32_t g_tf_physics_smoke[TF_SMOKE_COUNT];
#endif
unsigned tf_physics_smoke_gate(struct tf_state *s,unsigned k)
{
#ifdef WP_TF_SMOKE_TEST
 if(s)tf_physics_miss(s,TF_PHYS_SMOKE);
 if(k<TF_SMOKE_COUNT&&g_tf_physics_smoke[k]!=0xffffffffu)g_tf_physics_smoke[k]++;
 return 1;
#else
 (void)s;(void)k;return 0;
#endif
}
int tf_physics_environment(struct tf_state *s,TfEnvironment *e)
{
 *e=(TfEnvironment){0};uint32_t gen=s->generation;
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_ENV))return 0;
#endif
 if(!host.sample||!host.sample(s,e)||s->generation!=gen||e->generation!=gen||e->owner!=s->owner||e->valid!=TF_ENV_ALL){tf_physics_miss(s,TF_PHYS_ENV);return 0;}
 for(unsigned i=0;i<3;i++)if(!(e->position[i]>=-10000000&&e->position[i]<=10000000)){tf_physics_miss(s,TF_PHYS_ENV);return 0;}
 if(!(e->floor>=-10000000&&e->floor<=10000000)){tf_physics_miss(s,TF_PHYS_ENV);return 0;}
 return 1;
}
int tf_physics_allow(struct tf_state *s,unsigned group,unsigned a)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_ENTRY))return 0;
#endif
#ifdef WP_TF_COMBAT_TEST
 if(group==0u?!tf_combat_common_allowed(a):group==2u?(!tf_guard_available()||!tf_guard_controller_action(a)):(group!=1u||!tf_combat_action_allowed(a))){
  if(!tf_owner_remote(s))tf_combat_log_gated_action(a);
  return 0;
 }
#endif
#ifndef WP_TF_COMBAT_TEST
 /* Published default behavior: all GP-bearing actions and pure guard gated. */
 if(group==2u){tf_physics_miss(s,TF_PHYS_GUARD);return 0;}
 if(group==1u&&a<TF_ACTION_COUNT){
  unsigned guard=a==18;const TfAction *p=tf_actions+a;
  for(unsigned i=0;i<p->nevents;i++)if(tf_events[p->event0+i].id==16&&tf_events[p->event0+i].param)guard=1;
  if(guard){tf_physics_miss(s,TF_PHYS_GUARD);return 0;}
 }
#else
 /* W29 (MP2): owner client already validated ground/anchor/env/dash before netPlAction. */
 if(tf_owner_remote(s))return 1;
 if(group==2u&&a==3u&&(s->air||!s->drawn||FIELD(uint8_t,s->owner,0x2505)==2u))return 0;
#endif
 if(group==0&&a==200&&(!host.armor||!host.regen_pause)){
  if(!host.armor)tf_physics_miss(s,TF_PHYS_ARMOR);
  if(!host.regen_pause)tf_physics_miss(s,TF_PHYS_REGEN);return 0;
 }
 unsigned air=group==0?a==9:group==1?tf_air_action(a):0;
 if(group==1&&a<TF_ACTION_COUNT){const TfAction *p=tf_actions+a;
  for(unsigned i=0;i<p->nevents;i++){const TfEvent *e=tf_events+p->event0+i;if(e->id==1&&(e->param&3))air=1;}}
 if(air){TfEnvironment e;
  if(!host.move||!host.wall||!tf_physics_environment(s,&e)){
   if(!host.move)tf_physics_miss(s,TF_PHYS_MOVE);if(!host.wall)tf_physics_miss(s,TF_PHYS_WALL);return 0;
  }
  if(e.grounded)tf_air_ground(&s->physics.air,e.position);
  if(!s->physics.air.anchored){tf_physics_miss(s,TF_PHYS_ENV);return 0;}
 }
 return 1;
}
int tf_physics_move(struct tf_state *s,const float d[3])
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_MOVE))return 0;
#endif
 if(!host.move||!host.move(s,d)){tf_physics_miss(s,TF_PHYS_MOVE);return 0;}return 1;
}
int tf_physics_extra(struct tf_state *s)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_CALLBACK))return 1;
#endif
 if(s->group!=1||s->action>=TF_ACTION_COUNT)return 0;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): remote evade/air physics must not fight netPlPositionQuest or force local landings. */
 if(tf_owner_remote(s)){
  if(tf_air_action(s->action))return 1;
  return s->action==6||s->action==7||s->action==77||s->action==80||s->action==84||s->action==85||s->action==136||(s->action>=100&&s->action<=113);
 }
#endif
 uint32_t gen=s->generation;unsigned aerial=tf_air_action(s->action);TfEnvironment e;
 if(aerial&&!tf_physics_environment(s,&e)){if(s->generation==gen)tf_physics_safe_abort(s);return 1;}
 const TfStep *st=tf_steps+tf_actions[s->action].step0+s->sample.step;
 TfEvadeDrive drive=tf_evade_drive(s->action,st->motion,s->sample.frame,2*MS_MOT_SPEED(s->owner),s->sample.stall,
  tf_source_extender(s->skills.extender,s->physics.drawing_arts,s->physics.drawing_eligible,s->physics.weapon_level));
 if(drive.x||drive.z){
  if(aerial){float d[3]={drive.x,0,drive.z};if(!tf_physics_move(s,d)){if(s->generation==gen)tf_physics_safe_abort(s);return 1;}}
  else{struct tf_common_move d={drive.x,0,drive.z,TF_ROOT_NATIVE_MOTION};tf_native_root_delta(s->owner,&d);}
 }
 if(!aerial)return s->action==6||s->action==7||s->action==77||s->action==80||s->action==84||s->action==85||s->action==136||(s->action>=100&&s->action<=113);
 if(s->generation!=gen)return 1;
 TfAirSample q={0};q.action=s->action;q.motion=st->motion;q.loaded=s->motion.motion_loaded;q.blending=s->sample.stall;
 q.looping=s->motion.is_looping;q.loop_start=s->motion.loop_start;q.frame=s->sample.frame;
 q.floor=e.floor;q.wall_takeoff=e.wall_takeoff;q.grounded=e.grounded;q.airborne_skill=s->skills.airborne;
 q.contact=s->physics.contact;q.bounceable=s->physics.bounceable;
 s->physics.contact=0;
 for(unsigned i=0;i<3;i++)q.position[i]=e.position[i];
 if(!e.grounded||e.position[1]>e.floor+0.01f){
  s->air_lifted=1;s->launch_pending=0;
 }
 /* Never land before real liftoff. Only if pinned at floor height past the
  * action's step 0 (into looping fall mot 1445, or Air Pile past loop_start)
  * allow landing so a ceiling-pinned hunter cannot stall forever. */
 unsigned pinned_fall=(s->sample.step>=1u&&st->motion==1445u)||
  (s->action>=145u&&s->action<=148u&&s->motion.motion_loaded&&s->motion.is_looping&&s->sample.frame>=s->motion.loop_start);
 q.landing_allowed=(s->air_lifted&&!s->launch_pending)||(pinned_fall&&e.grounded);
 unsigned prev_phase=s->physics.air.phase;
 TfAirResult r;tf_air_update(&s->physics.air,&q,&r);
 if((((s->action>=52u&&s->action<=54u)||(s->action>=149u&&s->action<=152u))&&
     q.contact&&q.bounceable&&s->physics.air.v[1]>0.0f)||
    (s->action==34u&&prev_phase==0u&&s->physics.air.phase!=0u&&s->physics.air.v[1]>0.0f)){
  if(g_tf_combat.air_bounces_triggered!=0xffffffffu)g_tf_combat.air_bounces_triggered++;
 }
 if(!tf_physics_move(s,r.delta)){if(s->generation==gen)tf_physics_safe_abort(s);return 1;}if(s->generation!=gen)return 1;
 if(!tf_physics_environment(s,&e)){if(s->generation==gen)tf_physics_safe_abort(s);return 1;}
 float xyz[3]={e.position[0],e.position[1],e.position[2]};
 tf_air_ceiling(&s->physics.air,xyz,e.floor,0);
 if(xyz[1]!=e.position[1]){float d[3]={0,xyz[1]-e.position[1],0};if(!tf_physics_move(s,d)){if(s->generation==gen)tf_physics_safe_abort(s);return 1;}}
 if(s->generation!=gen)return 1;
 if(r.ryuki_contact&&(!host.ryuki||!host.ryuki(s)))tf_physics_miss(s,TF_PHYS_RYUKI);
 if(s->generation!=gen)return 1;
 if(r.wall){if(!host.wall(s))tf_physics_miss(s,TF_PHYS_WALL);return 1;}
 if(r.target){s->air=0;s->launch_pending=0;tf_start(s,r.target);}
 return 1;
}
void tf_physics_arm(struct tf_state *s){
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_ARM))return;
#endif
 tf_air_arm(&s->physics.air);
}
int tf_physics_contact(struct tf_state *s,uint32_t gen,unsigned bounceable)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_CONTACT))return 0;
#endif
 if(!s||!s->enabled||s->generation!=gen)return 0;s->physics.contact=1;s->physics.bounceable=!!bounceable;return 1;
}
int tf_physics_evaded(struct tf_state *s,uint32_t gen,uint32_t serial,unsigned power,unsigned ex_success)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_EVADED))return 0;
#endif
 if(!s||!s->enabled||s->generation!=gen||power>65535||ex_success>1)return 0;
 if(ex_success&&!tf_evade_ex_action(s->action))return 0;
 TfPhysics *p=&s->physics;
 if(p->has_evade_serial&&p->evade_generation==gen&&serial<=p->evade_serial)return 0;
 p->has_evade_serial=1;p->evade_generation=gen;p->evade_serial=serial;
 tf_mechanics_evade(s,power,ex_success);return 1;
}
static void clear_regen_pause(struct tf_state *s)
{
 if(!s->physics.regen_owned)return;
 if(s->owner){
  float cur=FIELD(float,s->owner,0x276c);
  if(cur>0.0f&&cur<=s->physics.regen_written)
   FN(void (*)(void *,float),0x2a2fc4)(s->owner,0.0f);
 }
 s->physics.regen_owned=0;s->physics.regen_written=0.0f;
}
int tf_physics_callback(struct tf_state *s,unsigned k,unsigned arg,const void *data)
{
#ifdef WP_TF_SMOKE_TEST
 if((k>=11&&k<=17)||k==TF_TICK||k==TF_MOTION||k==TF_EXTRA||k==TF_GUARDED||
    (k==TF_COMMON&&arg>=TF_COMMON_LOAD)){
  tf_physics_smoke_gate(s,TF_SMOKE_CALLBACK);return 1;
 }
#endif
 if(k==TF_EXTRA)return tf_physics_extra(s);
 if(k==TF_CLEANUP){
  s->physics.air.phase=0;s->physics.air.armed=0;s->physics.contact=0;s->physics.entry_skip=0u;
  s->armor=0.0f;
  if(s->physics.armor_owned&&host.armor)host.armor(s,0.0f);
  clear_regen_pause(s);
  return 1;
 }
 if(k==TF_TICK){
  uint32_t gen=s->generation;
  s->evade_cost=tf_evade_cost(&s->skills);
  s->common.extender=tf_source_extender(s->skills.extender,s->physics.drawing_arts,s->physics.drawing_eligible,s->physics.weapon_level);
  s->common.runner_scale=tf_skill_dash(&s->skills);
  if(s->armor_keep&&s->armor<4)s->armor=4;
  if(s->iframe_keep&&s->iframe<2)s->iframe=2;
  if(s->enabled&&s->armor>0){
   if(!host.armor||!host.armor(s,s->armor))tf_physics_miss(s,TF_PHYS_ARMOR);
  }else if(s->physics.armor_owned&&host.armor){
   host.armor(s,0.0f);
  }
  if(s->physics.regen_owned&&(!s->enabled||s->group!=0u||s->action!=200u))clear_regen_pause(s);
  if(s->generation!=gen)return 1;
#ifdef WP_TF_COMBAT_TEST
  if(s->enabled&&s->iframe_keep&&!tf_owner_remote(s))MS_IFRAMES(s->owner,2*s->iframe,0);
#else
  if(s->enabled&&s->iframe_keep)MS_IFRAMES(s->owner,2*s->iframe,0);
#endif
  return 1;
 }
 if(k>=11&&k<=12){
  if(k==12&&s->armor<4)s->armor=4;
  if(!host.armor||!host.armor(s,s->armor))tf_physics_miss(s,TF_PHYS_ARMOR);
  return 1;
 }
#ifdef WP_TF_COMBAT_TEST
 if(k==13||k==14){if(!tf_owner_remote(s)){s->iframe=tf_evade_iframes(arg,k==14,&s->skills)*0.5f;MS_IFRAMES(s->owner,2*s->iframe,1);}return 1;}
 if(k==15){if(!tf_owner_remote(s)){if(s->iframe<2)s->iframe=2;MS_IFRAMES(s->owner,2*s->iframe,0);}return 1;}
#else
 if(k==13||k==14){s->iframe=tf_evade_iframes(arg,k==14,&s->skills)*0.5f;MS_IFRAMES(s->owner,2*s->iframe,1);return 1;}
 if(k==15){if(s->iframe<2)s->iframe=2;MS_IFRAMES(s->owner,2*s->iframe,0);return 1;}
#endif
 if(k==16)return 1; /* W22c: source SET/KEEP/CLEAR is owned by tf_act, no combat narrowing. */
 if(k==TF_GUARDED)return 1; /* W22c: pre-cost hook owns the complete response. */
#ifdef WP_TF_SMOKE_TEST
 if(k==TF_INVULN){tf_physics_miss(s,TF_PHYS_EVADE_CONTACT);return 0;}
#else
 if(k==TF_INVULN)return 1; /* W26 S3c: observer hook at 0x16b3c8 is bound. */
#endif
#ifdef WP_TF_COMBAT_TEST
 if(k==17){if(!tf_owner_remote(s)){MS_STAMINA(s->owner,-150,0);s->stamina=0.5f*MS_STAMINA_NOW(s->owner);}return 1;}
 if(k==18){if(!tf_owner_remote(s))tf_combat_log_ex_spend(s->action,(int)s->ex);return 0;}
#else
 if(k==17){MS_STAMINA(s->owner,-150,0);s->stamina=0.5f*MS_STAMINA_NOW(s->owner);return 1;}
#endif
 if(k==TF_COMMON&&arg==TF_COMMON_REGEN_PAUSE){
  if(!host.regen_pause||!host.regen_pause(s)){tf_physics_miss(s,TF_PHYS_REGEN);return 0;}return 1;
 }
 if(k==TF_COMMON&&arg==TF_COMMON_WALL){if(!host.wall||!host.wall(s)){tf_physics_miss(s,TF_PHYS_WALL);return 0;}return 1;}
 (void)data;return 0;
}
void tf_physics_init(void){tf_set_entry_gate(tf_physics_allow);}
#endif
