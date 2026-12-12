/* Native ABI adapter, enabled only in the real W6 package build. */
#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_engine.h"
#include "tf_common_native.h"
#include "tf_mechanics.h"
#include "tf_physics.h"
#include "tf_hand.h"
#include "tf_combat.h"
#include "tf_hud.h"
#include "tf_guard_native.h"
#ifdef WP_TF_COMBAT_TEST
#include "tf_fx_sound.h"
#endif
static const struct tf_motion *motions;
static unsigned motion_count;
static struct tf_angle_convention angle_convention;
static unsigned angle_bound;
struct tf_safety_counters { uint32_t fall_gated, air_indirect_gated, logged_mask; };
struct tf_safety_counters g_tf_safety;
#ifdef WP_TF_SMOKE_TEST
struct tf_smoke_stats {
 uint32_t drawn_on, drawn_off, root_gated[11], indirect_gated[9], action_gated;
 uint32_t root_logged, indirect_logged, action_logged;
};
struct tf_smoke_stats g_tf_smoke;
#endif
int tf_bind_angle_convention(const struct tf_angle_convention *a)
{
 if(!a||(a->raw_sign!=1&&a->raw_sign!=-1)||(a->relative_sign!=1&&a->relative_sign!=-1))return 0;
 angle_convention=*a;angle_bound=1;return 1;
}
#include "tf_motion_data.inc"
#include "tf_command_bindings.inc"
int tf_bind_motions(const struct tf_motion *rows,unsigned n)
{
 if(!rows||n>256)return 0;
 for(unsigned i=0;i<n;i++){
  if(rows[i].slot>255||!(rows[i].length>0))return 0;
  for(unsigned j=0;j<i;j++)if(rows[j].source==rows[i].source||rows[j].slot==rows[i].slot)return 0;
 }
 motions=rows;motion_count=n;return 1;
}
static const struct tf_motion *motion(unsigned source)
{for(unsigned i=0;i<motion_count;i++)if(motions[i].source==source)return motions+i;return 0;}
int tf_native_queue_common(struct tf_state *s,const struct tf_common_motion *d)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_ENTRY))return 0;
#endif
 const struct tf_motion *m=motion(d->source);unsigned tag=tf_common_gu_action(s);
 if(!m||tag==0xffff)return 0;
 uint8_t *p=s->owner;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): remote action tag is already owned by incoming netPlAction. */
 if(MS_IS_LOCAL(p)&&(FIELD(uint16_t,p,0x2506)!=0x10||FIELD(uint16_t,p,0x250a)!=tag)){
#else
 if(FIELD(uint16_t,p,0x2506)!=0x10||FIELD(uint16_t,p,0x250a)!=tag){
#endif
  MS_SET_ACTION(p,0x10,tag,0);
  s->physics.entry_skip=1u;s->source_remainder=0;
 }
 MS_ACTION_FLAGS(p,d->root_owner==TF_ROOT_SOURCE_PHYSICS?2:0,1,0);
 tf_clock_queue(&s->motion,0,d->blend,0,m->length,m->loop_start,m->looping);
 MS_SET_MOTION(p,5000+m->slot,(float)d->blend,0);
 MS_SET_TABLE(p,TF_COMMON_CONTROLLER_TABLE,0);return 1;
}
void tf_native_root_delta(uint8_t *p,const struct tf_common_move *m)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(wp_tf_find(p),TF_SMOKE_MOVE))return;
#endif
 /* GU's yaw transform: local+Z forward, local+X right; world position40/44/48.
  * Source-relative sign selection remains gated by cardinal traces. */
 float yaw=FIELD(uint16_t,p,0xfec)*MS_U16_RAD,c=cosf_gu(yaw),sn=sinf_gu(yaw);
 FIELD(float,p,0x40)+=c*m->x+sn*m->z;
 FIELD(float,p,0x44)+=m->y;
 FIELD(float,p,0x48)+=c*m->z-sn*m->x;
}
static int matches(struct tf_state *s,unsigned slot)
{
 if(slot>=2||!s->owned[slot].active)return 0;
 uint8_t *p=s->owner,*a=p+0x3020+0xb8*slot;
 return FIELD(uint8_t *,a,0xc)==p&&FIELD(uint8_t *,a,0x70)==p&&
 FIELD(const uint8_t *,a,0x84)==s->owned[slot].resource&&FIELD(uint32_t,a,0x88)==s->owned[slot].shape;
}
int tf_claim_attack(struct tf_state *s,unsigned slot,unsigned hit)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_ARM))return 0;
#endif
 if(slot>=2||!s->enabled)return 0;
 uint8_t *a=s->owner+0x3020+0xb8*slot;
 s->owned[slot].resource=FIELD(const uint8_t *,a,0x84);
 s->owned[slot].shape=FIELD(uint32_t,a,0x88);s->owned[slot].generation=s->generation;
 s->owned[slot].hit=hit;s->owned[slot].active=s->owned[slot].resource!=0;
 if(matches(s,slot))FIELD(uint8_t,a,0x9f)=0; /* W7 HDP also forbids mounting. */
 if(s->owned[slot].active)tf_physics_arm(s);
 return s->owned[slot].active;
}
void tf_native_release(struct tf_state *s,int live)
{
 if(live&&s->owner&&s->charge.speed_dirty)MS_MOT_SPEED(s->owner)=1.0f;
 s->charge.speed_dirty=0;
 if(live)for(unsigned i=0;i<2;i++)if(matches(s,i)){
  uint8_t *a=s->owner+0x3020+0xb8*i;FIELD(uint8_t,a,5)=0;
  FIELD(float,a,0x5c)=FIELD(float,a,0x60)=0;
 }
 s->pending=0;for(unsigned i=0;i<2;i++)s->owned[i].active=0;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2, R17 minor): flush persistent FX auras on hunter teardown/reclamation. */
 if(!live)tf_fx_sound_release(s);
#endif
}
void tf_physics_safe_abort(struct tf_state *s)
{
 if(!s)return;
 s->air=0;s->land_end=0;s->launch_pending=0;s->air_lifted=0;s->physics.entry_skip=0u;
 uint8_t *p=s->owner;
 tf_interrupt(s);
 if(!p)return;
#ifdef WP_TF_COMBAT_TEST
 if(MS_IS_LOCAL(p)&&g_tf_combat.env_aborts!=0xffffffffu)g_tf_combat.env_aborts++;
#else
 if(g_tf_combat.env_aborts!=0xffffffffu)g_tf_combat.env_aborts++;
#endif
 if(FIELD(uint16_t,p,0x2506)==0x10){
  void *sc=*(void **)MAIN(0x021270e0);
  float fy=0.0f;
  if(sc&&FN(int (*)(void *,float *),0x2e8c24)(p,&fy)==1&&(fy>=-1e7f&&fy<=1e7f)){
   if(FIELD(float,p,0x44)>fy+30.0f){
    s->physics.abort_fall_native=1u;
    MS_SET_ACTION(p,4,1,0);
    return;
   }
   if(FIELD(float,p,0x44)<fy)FIELD(float,p,0x44)=fy;
  }
  MS_TO_NEUTRAL(p,0,4,0,0,0,0);
 }
}
static void set_drawn(uint8_t *p,unsigned drawn)
{
 unsigned was=ms_drawn(p);
 ((void (*)(void *,uint32_t))MS_VT(p,0x46c))(p,drawn?1u:0u);
 if(drawn&&!was)MS_DRAW_FLAG(p,1);
 else if(!drawn)MS_DRAW_FLAG(p,0);
}
static int host(struct tf_state *s,unsigned k,unsigned arg,const void *data)
{
 uint8_t *p=s->owner;
 uint32_t generation=s->generation;
 int serviced=tf_physics_callback(s,k,arg,data);
 if(s->generation!=generation)return 1;
 if(k==TF_COMMON){
  if(serviced)return 1;
  if(arg>=TF_COMMON_LOAD)return tf_common_native(s,arg,data);
  if(arg==9){
   tf_common_native_sample(s);
   if(!s->common.environment_valid){
    g_tf_safety.fall_gated++;s->missed[TF_COMMON]++;s->air=0;s->land_end=0;
    if(!(g_tf_safety.logged_mask&1u)){g_tf_safety.logged_mask|=1u;logf("tonfa: gated drawn fall a=9 (environment_valid=0)");}
    return 0;
   }
  }
  return tf_common_start(s,arg);
 }
 if(k==TF_CLEANUP){tf_native_release(s,1);return 1;}
 if(k==TF_MOTION){
  const TfStep *st=data;const struct tf_motion *m=motion(st->motion);
  if(!m||st->start_frame>=m->length||(st->kind==4&&st->frame>=m->length))return 0;
#ifdef WP_TF_COMBAT_TEST
  if(MS_IS_LOCAL(p)&&(FIELD(uint16_t,p,0x2506)!=0x10||FIELD(uint16_t,p,0x250a)!=s->action)){
#else
  if(FIELD(uint16_t,p,0x2506)!=0x10||FIELD(uint16_t,p,0x250a)!=s->action){
#endif
   MS_SET_ACTION(p,0x10,s->action,0);
   s->physics.entry_skip=1u;s->source_remainder=0;
  }
  if(!arg){
   MS_ACTION_FLAGS(p,(s->air||tf_air_action(s->action))?2:0,1,0);
   if(s->action==11u||s->action==12u||s->action==23u){
#ifdef WP_TF_COMBAT_TEST
    if(MS_IS_LOCAL(p)&&g_tf_combat.jumps_started!=0xffffffffu)g_tf_combat.jumps_started++;
#else
    if(g_tf_combat.jumps_started!=0xffffffffu)g_tf_combat.jumps_started++;
#endif
   }
  }
  FIELD(uint8_t,p,5)=arg+1;
  tf_clock_queue(&s->motion,arg,st->blend,st->start_frame,m->length,m->loop_start,m->looping);
  MS_SET_MOTION(p,5000+m->slot,(float)st->blend,(float)st->start_frame);
  unsigned table=2000+TF_COMMON_TABLE_COUNT+tf_actions[s->action].step0+arg;
  if(arg)MS_SET_TABLE_KEEP(p,table,0,1);else MS_SET_TABLE(p,table,0);
  return 1;
 }
 if(k==TF_FINISH){
#ifdef WP_TF_COMBAT_TEST
  /* W29 (MP2): remote air land_end (target 9) holds fall motion until netPlAction arrives. */
  if(!MS_IS_LOCAL(p)&&s->action==9u)return 1;
#endif
  if(s->action&&tf_notify(s,TF_COMMON,s->action,0))return 1;
  s->air=0;s->land_end=0;s->launch_pending=0;s->air_lifted=0;s->physics.entry_skip=0u;
  MS_TO_NEUTRAL(p,0,4,0,0,0,0);
  return 1;
 }
 if(k==1){MS_ACTION_FLAGS(p,(arg&2u)?2u:0u,(arg&1u)?1u:0u,0);return 1;}
 if(k==2){set_drawn(p,arg!=0);return 1;}
 if(k==20){tf_hand_event(s,0,arg);return 1;}
 if(k==21){tf_hand_event(s,1,arg);return 1;}
 if(k==TF_PARTS){return 1;}
 return serviced;
}
void tf_native_init(void){
 static const struct tf_angle_convention live_conv={0,0x4000,1,-1};
 tf_set_host(host);tf_bind_angle_convention(&live_conv);tf_bind_motions(tf_w4_motions,sizeof tf_w4_motions/sizeof *tf_w4_motions);tf_common_native_init();tf_mechanics_init();tf_physics_init();tf_combat_init();
 /* Binding failure never exposes an unbacked controller. COMBAT only. */
 unsigned ready=motion(1005)&&motion(1006)&&motion(1007)&&motion(1450)&&motion(1451);
 tf_guard_native_init(ready);
}
static struct tf_state *state(uint8_t *p){return wp_tf_of(p);}
static void report(struct tf_state *s)
{
 /* Logged once per domain on first miss; exact cumulative counters in sidecar. */
 for(unsigned i=0;i<TF_HOOK_COUNT;i++)if(s->missed[i]&&!(s->reported[i/32]&(1u<<(i%32)))){
  s->reported[i/32]|=1u<<(i%32);
#ifndef WP_TF_RELEASE
  logf("tonfa: unimplemented callback %u action %u generation %u",i,s->action,s->generation);
#endif
 }
}
static void reconcile(uint8_t *p,struct tf_state *s)
{
 uint8_t area=FIELD(uint8_t,p,0x1054);
 if(s->physics.area_valid&&area!=s->physics.last_area){
  s->physics.air.anchored=0;s->physics.abort_fall_native=0;
  if(s->enabled&&(s->air||(s->group==1&&tf_air_action(s->action))||(s->group==0&&s->action==9))){
#ifdef WP_TF_COMBAT_TEST
   if(!MS_IS_LOCAL(p)){s->air=0;s->land_end=0;s->launch_pending=0;s->air_lifted=0;s->physics.entry_skip=0u;tf_interrupt(s);}
   else tf_physics_safe_abort(s);
#else
   tf_physics_safe_abort(s);
#endif
  }
 }
 s->physics.last_area=area;s->physics.area_valid=1u;
 unsigned grp=FIELD(uint16_t,p,0x2506);
 if(grp!=4u)s->physics.abort_fall_native=0;
 if(s->enabled&&(grp!=0x10u||FIELD(uint16_t,p,0x250a)!=tf_common_gu_action(s))){
  s->air=0;s->land_end=0;s->launch_pending=0;s->air_lifted=0;s->physics.entry_skip=0u;
  if(grp==0x40u)s->physics.air.anchored=0;
  tf_interrupt(s);
 }
}
static uint16_t tf_dynamic_relative(uint8_t *p,uint16_t rel_screen)
{
 /* W17b live-solved dynamic hunter-relative angle:
  *   cam_yaw = round(atan2f(target.x - eye.x, target.z - eye.z) * 65536 / 2pi)
  *   hunter_rel = (uint16_t)(rel_screen + (uint16_t)(hunter_yaw - cam_yaw))
  * Falls back safely to camera-behind-hunter rel_screen on null/degenerate camera. */
 uint8_t *cm=MS_CAM_MGR;
 if(!cm)return rel_screen;
 uint8_t *cam=FIELD(uint8_t *,cm,0x54);
 if(!cam)return rel_screen;
 float dx=FIELD(float,cam,0x60)-FIELD(float,cam,0x40);
 float dz=FIELD(float,cam,0x68)-FIELD(float,cam,0x48);
 float d2=dx*dx+dz*dz;
 if(!(d2>=1e-8f&&d2<=1e30f))return rel_screen;
 float rad=atan2f_gu(dx,dz)*10430.378350470453f;
 int32_t cam_i=(int32_t)(rad>=0.0f?rad+0.5f:rad-0.5f);
 uint16_t cam_yaw=(uint16_t)cam_i;
 uint16_t hunter_yaw=FIELD(uint16_t,p,0xfec);
 return (uint16_t)(rel_screen+(uint16_t)(hunter_yaw-cam_yaw));
}
static void input(uint8_t *p)
{
 FN(ms_p1_t,0x27e770)(p);
 struct tf_state *s=state(p);if(!s)return;s->physics.entry_skip=0u;reconcile(p,s);
 unsigned rm=FN(uint32_t (*)(void),0x65f93c)();
 unsigned zm=FN(uint32_t (*)(void),0x65fa04)();
 /* Movement (left) stick: +0x140c angle (already confusion-inverted by slot 138
  * 0x2a79cc) / +0x1410 magnitude. Never read camera (right) stick +0x140e/+0x1412. */
 unsigned mag=FIELD(uint16_t,p,0x1410);if(mag>127)mag=127;
 struct tf_pad pad={FIELD(uint16_t,p,0x13f4),FIELD(uint16_t,p,0x13f8),FIELD(uint32_t,p,0x1444),rm==0x800,
  FIELD(uint16_t,p,0x140c),mag,ms_drawn(p),0};
 unsigned grp=FIELD(uint16_t,p,0x2506);
 pad.eligible=pad.drawn&&(grp==1||grp==2||(grp==0x10&&!(s->enabled&&s->group==0&&s->action==200)));
#ifdef WP_TF_SMOKE_TEST
 if(s->drawn!=pad.drawn){
  if(pad.drawn)g_tf_smoke.drawn_on++;else g_tf_smoke.drawn_off++;
  logf("tonfa-smoke: drawn=%u (on=%u off=%u)",pad.drawn,g_tf_smoke.drawn_on,g_tf_smoke.drawn_off);
 }
#endif
 s->drawn=pad.drawn;s->stamina=MS_STAMINA_NOW(p)*0.5f;
 struct tf_pad history=pad;
 if(angle_bound){
  uint16_t raw=(uint16_t)(angle_convention.raw_sign*(int16_t)(pad.angle-angle_convention.raw_origin));
  uint16_t rel_screen=(uint16_t)(angle_convention.relative_sign*(int16_t)(raw-angle_convention.relative_origin));
  uint16_t relative=tf_dynamic_relative(p,rel_screen);
  history.angle=raw;pad.angle=relative;tf_direction_source(s,relative,mag>=80);
 }else{
  s->direction.angle=pad.angle;s->direction.stick=mag>=80;
  s->direction.source_valid=0;s->direction.ground_class=-1;s->direction.second_side=-1;
 }
 s->logical=tf_translate(&pad);
#ifdef WP_TF_RELEASE
 /* HF1 (DECISIONS 96): Unsheathed Dash off in the release build. The double-tap
  * detector is the only producer of logical bit 11 (dash entry 158 -> 200/202). */
 (void)history;
#else
 if(tf_dash_tick(s,&history,FIELD(float,p,0x1c))&&angle_bound)s->logical|=1u<<11;
#endif
 if(MS_IS_LOCAL(p))tf_timers(s,FIELD(float,p,0x1c));
#ifndef WP_TF_SMOKE_TEST
 /* W21 S4a: hand off native drawn ledge drops (group 4 actions 0/1/14, mem.bin
  * 0x2e6a24/0x2e8ae4/0x2a9444 -> 0x2c8424) to Tonfa Drawn Fall g0:9 (tag 706). */
#ifdef WP_TF_COMBAT_TEST
 if(MS_IS_LOCAL(p)&&!s->enabled&&pad.drawn&&!s->physics.abort_fall_native&&grp==4u){
#else
 if(!s->enabled&&pad.drawn&&!s->physics.abort_fall_native&&grp==4u){
#endif
  unsigned g4act=FIELD(uint16_t,p,0x250a);
  if(g4act==0u||g4act==1u||g4act==14u){
   tf_common_native_sample(s);
   if(s->common.environment_valid){
    if(!s->physics.air.anchored){
     float xyz[3]={FIELD(float,p,0x40),FIELD(float,p,0x44),FIELD(float,p,0x48)};
     tf_air_ground(&s->physics.air,xyz);
    }
    if(tf_common_start(s,9u)){
     s->source_remainder=0;s->logical_pending|=s->logical;
     if(g_tf_combat.falls_started!=0xffffffffu)g_tf_combat.falls_started++;
    }
   }
  }
 }
#endif
 /* Native common words survive completely while sheathed, both R options. */
 if(pad.drawn){
#ifdef WP_TF_SMOKE_TEST
  if((pad.held&rm)&&(pad.trig&(0x10|0x80))){
   FIELD(uint32_t,p,0x1414)&=~((1u<<4)|(1u<<24)|(3u<<13));
   FIELD(uint32_t,p,0x1418)&=~((1u<<6)|(3u<<17));
  }
#else
  /* Drawn B is owned by Tonfa Steps (never native GS roll 1/6, 1/13, 1/14).
   * Drawn Y while Guard (R) is held never sheathes (D115: R+Y retired); Y alone keeps CID_SHEATHE (3u<<13). */
  FIELD(uint32_t,p,0x1414)&=~((1u<<4)|(1u<<24));
  FIELD(uint32_t,p,0x1418)&=~((1u<<6)|(3u<<17));
  if((pad.held&rm)||(s->enabled&&s->group==0&&s->action==200))FIELD(uint32_t,p,0x1414)&=~(3u<<13);
#endif
  /* D115: Drawn ZR (0x65fa04()) is Tonfa EX Evade; clear GU Hunter Art 3
   * (system id 0x42, bit 2 of p+0x143c set by slot 138 0x2a7c34 -> 0x285ea0)
   * without touching camera bits (+0x1434) or Item Bar. */
  if(pad.trig&zm)FIELD(uint32_t,p,0x143c)&=~(1u<<2);
  if(s->enabled){ /* VM owns source cancels; no native single-button steal. */
   /* HF1 (DECISIONS 95): clear only the class ids +0x1424..+0x1433 (0x285e54).
    * The system ids +0x1434..+0x1443 (0x285ea0) hold the camera directions 1..4
    * the quest camera polls through slot 186 (0x285ee8, camera 0x258d4..0x25a74)
    * and the item-bar inputs; GS / Magnet Spike keep them during attacks too. */
   for(unsigned i=0;i<4;i++)FIELD(uint32_t,p,0x1424+4*i)=0;
  }else{
   static const uint8_t roots[TF_ROOT_COUNT][2]={{19,15},{18,15},{6,0},{7,0},{1,1},{5,0},{2,0},{3,0},{0,1},{8,0},{11,0}};
   for(unsigned i=0;i<TF_ROOT_COUNT;i++)if((s->logical&(1u<<roots[i][0]))&&tf_condition(s,roots[i][1])==2){
#ifdef WP_TF_SMOKE_TEST
    g_tf_smoke.root_gated[i]++;
    if(!(g_tf_smoke.root_logged&(1u<<i))){g_tf_smoke.root_logged|=1u<<i;logf("tonfa-smoke: gated root %u (logical=%x)",i,s->logical);}
#elif defined(WP_TF_COMBAT_TEST)
    if(!tf_combat_root_allowed(i)){tf_combat_log_gated_root(i,s->logical);}
    else{MS_SET_CLASS_ID(p,TF_ROOT_BIT_FIRST+i);}
#else
    MS_SET_CLASS_ID(p,TF_ROOT_BIT_FIRST+i);
#endif
   }
  }
 }
 report(s);
}
static void action(uint8_t *p)
{
 struct tf_state *s=state(p);if(!s)return;
 if(FIELD(uint16_t,p,0x2506)!=0x10){reconcile(p,s);return;}
 unsigned a=FIELD(uint16_t,p,0x250a);
#ifdef WP_TF_SMOKE_TEST
 g_tf_smoke.action_gated++;
 if(!g_tf_smoke.action_logged){g_tf_smoke.action_logged=1;logf("tonfa-smoke: gated action 0x10/%u (count=%u)",a,g_tf_smoke.action_gated);}
 MS_TO_NEUTRAL(p,0,4,0,0,0,0);report(s);return;
#elif defined(WP_TF_COMBAT_TEST)
 if(!tf_combat_gu_action_allowed(a)){
  if(MS_IS_LOCAL(p))tf_combat_log_gated_action(a);
  if(MS_IS_LOCAL(p)&&s->enabled&&(s->air||(s->group==1&&tf_air_action(s->action))||(s->group==0&&s->action==9)))tf_physics_safe_abort(s);
  else MS_TO_NEUTRAL(p,0,4,0,0,0,0);
  report(s);return;
 }
#endif
 if(a==18&&s->enabled&&s->group==2&&tf_guard_controller_action(s->action)){
  if(s->physics.entry_skip){
   s->physics.entry_skip=0u;s->source_remainder=0;s->logical_pending|=s->logical;report(s);return;
  }
  tf_source_advance(s,FIELD(float,p,0x1c),s->logical,
   !!(FIELD(uint16_t,p,0x13f4)&FN(uint32_t (*)(void),0x65f93c)()),MS_MOT_SPEED(p)*2.0f,0);
  report(s);return;
 }
#ifdef WP_TF_COMBAT_TEST
 if(a==18){
  s->drawn=ms_drawn(p);
  if(!tf_guard_begin(s))MS_TO_NEUTRAL(p,0,4,0,0,0,0);
  else {s->source_remainder=0;s->logical_pending|=s->logical;}
  report(s);return;
 }
#endif
 int common=tf_common_source_action(a);
 if(common>=0){
  if(common==9){
#ifdef WP_TF_COMBAT_TEST
   /* W29 (MP2): remote Drawn Fall follows netPlAction without local floor-probe rejection. */
   if(MS_IS_LOCAL(p)){
#endif
   tf_common_native_sample(s);
   if(!s->common.environment_valid){
    g_tf_safety.fall_gated++;s->missed[TF_COMMON]++;s->air=0;s->land_end=0;
    if(!(g_tf_safety.logged_mask&2u)){g_tf_safety.logged_mask|=2u;logf("tonfa: gated drawn fall tag %u (environment_valid=0)",a);}
    tf_physics_safe_abort(s);report(s);return;
   }
#ifdef WP_TF_COMBAT_TEST
   }
#endif
  }
  if(!s->enabled||s->group!=0||s->action!=(unsigned)common){
   s->drawn=ms_drawn(p);
   if(!tf_common_start(s,common)){MS_TO_NEUTRAL(p,0,4,0,0,0,0);report(s);return;}
   /* Native entry is the queue update k=0, not its first active tick. */
   s->source_remainder=0;s->logical_pending|=s->logical;report(s);return;
  }
  if(s->physics.entry_skip){
   s->physics.entry_skip=0u;s->source_remainder=0;s->logical_pending|=s->logical;report(s);return;
  }
  tf_source_advance(s,FIELD(float,p,0x1c),s->logical,0,MS_MOT_SPEED(p)*2.0f,0);
#ifdef WP_TF_COMBAT_TEST
  if(MS_IS_LOCAL(p)&&s->enabled&&s->group==0&&s->action==200&&FIELD(uint16_t,p,0x1410)>=10){
#else
  if(s->enabled&&s->group==0&&s->action==200&&FIELD(uint16_t,p,0x1410)>=10){
#endif
   /* Frontier 0x109beef0->0x109aa070(deadzone <0x0a)->0x109a9fa0 + 0x10a5ef80:
    * Tonfa turn rate mhfdat[0x65c][11].+0xc4 = 0x0fa4 (4004)/30Hz tick = 2002/GU frame. */
   float dt=FIELD(float,p,0x1c);
   if(dt>0.0f){
    float r=2002.0f*dt+0.5f;
    int32_t cap=r>=32768.0f?32768:(int32_t)r;
    int32_t err=(int16_t)(uint16_t)(0u-s->direction.angle);
    if(err>cap)err=cap;else if(err<-cap)err=-cap;
    uint16_t ny=(uint16_t)(FIELD(uint16_t,p,0xfec)+err);
    FIELD(uint32_t,p,0xfec)=ny;FIELD(uint32_t,p,0x14a0)=ny;
   }
  }
#ifdef WP_TF_COMBAT_TEST
  if(MS_IS_LOCAL(p))
#endif
  {unsigned want=tf_common_gu_action(s);if(s->enabled&&want!=0xffffu&&FIELD(uint16_t,p,0x250a)!=want)MS_SET_ACTION(p,0x10,want,0);}
  report(s);return;
 }
 if(a>=153){
#ifdef WP_TF_COMBAT_TEST
  /* W29 (MP2): doAction (0x2ab670) broadcasts virtual tags 153..162 before slot 201
   * resolves them; ignore transient virtual tags on remote hunters and await the resolved netPlAction. */
  if(!MS_IS_LOCAL(p)){report(s);return;}
#endif
  if(!tf_dispatch(s,a))MS_TO_NEUTRAL(p,0,4,0,0,0,0);
  else s->source_remainder=0;
  report(s);return;
 }
 if(!s->enabled||s->group!=1||a!=s->action){
  if(!tf_start(s,a)){MS_TO_NEUTRAL(p,0,4,0,0,0,0);report(s);return;}
  if(!ms_drawn(p)){set_drawn(p,1);s->drawn=1;}
  s->source_remainder=0;s->logical_pending|=s->logical;report(s);return;
 }
 if(s->physics.entry_skip){
  s->physics.entry_skip=0u;s->source_remainder=0;s->logical_pending|=s->logical;report(s);return;
 }
 /* P208 is our source clock; GU's blend countdown is never reinterpreted.
  * GU render/root advancement remains native; no second root integrator here. */
 float speed=MS_MOT_SPEED(p)*2.0f;
 tf_source_advance(s,FIELD(float,p,0x1c),s->logical,
  !!(FIELD(uint16_t,p,0x13f4)&FN(uint32_t (*)(void),0x65f93c)()),speed,0);
#ifdef WP_TF_COMBAT_TEST
 if(MS_IS_LOCAL(p))
#endif
 {unsigned want=tf_common_gu_action(s);if(s->enabled&&want!=0xffffu&&FIELD(uint16_t,p,0x250a)!=want)MS_SET_ACTION(p,0x10,want,0);}
 report(s);
}
static void after(uint8_t *p)
{
 MS_AFTER_UPDATE_GU(p);struct tf_state *s=state(p);if(!s)return;
 s->physics.entry_skip=0u;reconcile(p,s);if(!MS_IS_LOCAL(p))tf_timers(s,FIELD(float,p,0x1c));
 tf_hud_after(s,FIELD(float,p,0x1c));
#ifndef WP_TF_SMOKE_TEST
#ifdef WP_TF_COMBAT_TEST
 if(MS_IS_LOCAL(p)&&!s->enabled&&FIELD(uint8_t,p,0x2505)!=2u&&FIELD(uint16_t,p,0x2506)!=4u){
#else
 if(!s->enabled&&FIELD(uint8_t,p,0x2505)!=2u&&FIELD(uint16_t,p,0x2506)!=4u){
#endif
  TfEnvironment e;
  if(tf_physics_environment(s,&e)&&e.grounded)tf_air_ground(&s->physics.air,e.position);
 }
 if(!s->enabled&&FIELD(uint16_t,p,0x2506)==0x40u){tf_combat_ukemi_tick(s);}
#endif
 tf_notify(s,TF_PARTS,0,0);tf_notify(s,TF_FX_SOUND_HUD,0,0);report(s);
}
static void reset(uint8_t *p,unsigned k){
 (void)k;struct tf_state *s=state(p);
 if(s){
  s->air=0;s->land_end=0;s->launch_pending=0;s->air_lifted=0;s->physics.entry_skip=0u;
  s->physics.air.anchored=0;s->physics.abort_fall_native=0;s->physics.area_valid=0;
  if(FIELD(uint16_t,p,0x2506)==0x10u&&FIELD(uint8_t,p,0x2505)==2u)MS_MOVE_STATE(p,0);
  tf_interrupt(s);
 }
}
static unsigned mode(uint8_t *p){struct tf_state *s=state(p);return s?s->mode==2:0;}
static void hit(uint8_t *p,unsigned a,unsigned b,unsigned c)
{struct tf_state *s=state(p);uint32_t v[]={a,b,c};if(s)tf_notify(s,TF_CONTACT,0,v);}
static void guarded(uint8_t *p,unsigned a,unsigned b,unsigned c)
{struct tf_state *s=state(p);uint32_t v[]={a,b,c};if(s)tf_notify(s,TF_GUARDED,0,v);}
static int invuln(uint8_t *p){struct tf_state *s=state(p);if(s)tf_notify(s,TF_INVULN,0,0);return (FIELD(uint8_t,p,0x274a)&1)||FIELD(float,p,0x2b40)>0;}
static const uint16_t *indirect(uint8_t *p,unsigned k)
{
 static uint16_t row[3];unsigned rm=FN(uint32_t (*)(void),0x65f93c)();
 tf_indirect(k,FIELD(uint16_t,p,0x2506)==2,FIELD(uint16_t,p,0x2506)==4,!!(FIELD(uint16_t,p,0x13f4)&rm),row);
 if(k==5&&row[0]==0x10&&row[1]==52){
  struct tf_state *s=state(p);
  if(s){
   tf_common_native_sample(s);
   if(s->common.environment_valid&&!s->physics.air.anchored){
    float xyz[3]={FIELD(float,p,0x40),FIELD(float,p,0x44),FIELD(float,p,0x48)};
    tf_air_ground(&s->physics.air,xyz);
   }
  }
  if(!s||!s->common.environment_valid){
   g_tf_safety.air_indirect_gated++;if(s)s->missed[TF_COMMON]++;
   if(!(g_tf_safety.logged_mask&4u)){g_tf_safety.logged_mask|=4u;logf("tonfa: gated air indirect k=5->52 (environment_valid=0)");}
   row[0]=1;row[1]=0;row[2]=0;
  }
 }
#ifdef WP_TF_SMOKE_TEST
 if(row[0]==0x10){
  unsigned idx=k<9?k:8,orig=row[1];
  g_tf_smoke.indirect_gated[idx]++;
  if(!(g_tf_smoke.indirect_logged&(1u<<idx))){
   g_tf_smoke.indirect_logged|=1u<<idx;
   logf("tonfa-smoke: gated indirect k=%u (orig=0x10/%u)",k,orig);
  }
  row[0]=1;row[1]=(k<=1)?1:0;row[2]=0;
 }
#elif defined(WP_TF_COMBAT_TEST)
 tf_combat_indirect_gate(k,row);
#endif
 return row;
}
static void pick(uint8_t *p,unsigned slot,unsigned k,int frame)
{unsigned id=tf_common_table(slot,k,ms_drawn(p),FIELD(uint16_t,p,0x2506));if(id)MS_SET_TABLE(p,id,frame);}
static void p392(uint8_t *p,int f){pick(p,392,0,f);}static void p398(uint8_t *p){pick(p,398,0,0);}
static void p404(uint8_t *p){pick(p,404,0,0);}static void p412(uint8_t *p){pick(p,412,0,0);}
static void p405(uint8_t *p,int a,int b,unsigned k){(void)a;(void)b;pick(p,405,k,0);}
static void p406(uint8_t *p,unsigned k){pick(p,406,k,0);}static void p407(uint8_t *p,unsigned k){pick(p,407,k,0);}
static void p408(uint8_t *p,unsigned k){pick(p,408,k,k==1?10:0);}
static void p413(uint8_t *p,int f){pick(p,413,0,f);}static void p414(uint8_t *p){pick(p,414,0,0);}
static void p415(uint8_t *p,unsigned a,unsigned k){if(!a)pick(p,415,k,0);}static void p416(uint8_t *p){pick(p,416,0,0);}
static uint32_t param22(uint8_t *p){return FN(uint32_t (*)(void *,unsigned),0x282870)(p,0x22);}
static uint32_t param24(uint8_t *p){return FN(uint32_t (*)(void *,unsigned),0x282870)(p,0x24);}
static uint32_t param2c(uint8_t *p){return FN(uint32_t (*)(void *,unsigned),0x282870)(p,0x2c);}
uint32_t tf_native_slot(unsigned slot)
{
#define CASE(s,f) case s:return (uint32_t)(uintptr_t)f
 switch(slot){CASE(139,input);CASE(201,action);CASE(45,after);CASE(386,reset);CASE(215,mode);
 CASE(37,hit);CASE(356,guarded);CASE(357,tf_guard_state);CASE(44,invuln);CASE(187,indirect);CASE(290,param22);CASE(291,param24);CASE(548,param2c);
 CASE(392,p392);CASE(398,p398);CASE(404,p404);CASE(405,p405);CASE(406,p406);CASE(407,p407);CASE(408,p408);
 CASE(412,p412);CASE(413,p413);CASE(414,p414);CASE(415,p415);CASE(416,p416);default:return 0;}
#undef CASE
}
int tf_motion_c(uint32_t *r){(void)r;return 0;} /* Descriptor path is TF_MOTION, native hook falls through. */
int tf_cancel_c(uint32_t *r,unsigned row)
{
 uint8_t *p=(uint8_t *)(uintptr_t)r[R0];struct tf_state *s=wp_tf_find(p);
 unsigned caller=r[LR]-MAIN_BASE;if(!s||!s->enabled||(caller!=0x2ea984&&caller!=0x2eb298))return 0;
 if(s->group==0||s->group==2){r[R0]=0;return 1;} /* own common controller owns all cancels */
 const TfAction *a=&tf_actions[s->action];if(row>=a->ncancels){r[R0]=0;return 1;}
#ifdef WP_TF_COMBAT_TEST
 if(!tf_combat_dispatch_allowed(tf_cancels[a->cancel0+row].next)){r[R0]=0;return 1;}
#endif
 unsigned bits=s->windows[row],mask=caller==0x2ea984?3:12;
 r[R0]=(bits&mask)==(caller==0x2ea984?1:4);return 1;
}
int tf_attack_live_c(uint32_t *r)
{
 unsigned caller=r[LR]-MAIN_BASE;if(caller!=0x16ac74&&caller!=0x16b1b8)return 0;
 uint8_t *a=(uint8_t *)(uintptr_t)r[R0];if(!a)return 0;
 uint8_t *p=FIELD(uint8_t *,a,0xc);struct tf_state *s=wp_tf_find(p);if(!s)return 0;
 unsigned slot=a==p+0x3020?0:a==p+0x30d8?1:2;if(!matches(s,slot))return 0;
 if(s->enabled&&s->owned[slot].generation==s->generation&&FIELD(uint16_t,p,0x2506)==0x10&&FIELD(uint16_t,p,0x250a)==s->action){
  FIELD(uint8_t,a,0x9f)=0;return 0;
 }
 tf_interrupt(s);r[R0]=0;return 1;
}
#endif
