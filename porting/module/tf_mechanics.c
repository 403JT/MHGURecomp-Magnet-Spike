#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_mechanics.h"
#include "tf_shapes.h"
#include "tf_combat.h"
static TfMechanicsHost host;
static uint32_t missing[TF_MECH_DOMAINS];
static void miss(unsigned k){if(missing[k]!=0xffffffffu)missing[k]++;}
uint32_t tf_mechanics_missing(unsigned k){return k<TF_MECH_DOMAINS?missing[k]:0;}
void tf_mechanics_bind(const TfMechanicsHost *h){host=h?*h:(TfMechanicsHost){0};}
const TfGauges *tf_gauge_view(const struct tf_state *s){return s?&s->gauges:0;}
static void push(struct tf_state *s){s->ex=s->gauges.ex;s->resonance=s->gauges.kyomei;}
static int callback(struct tf_state *s,unsigned k,unsigned p,const void *data)
{
 TfGauges *g=&s->gauges;
 if(k==TF_TICK){
  TfGaugeSample sample;
  tf_skills_native(s->owner,&s->skills);
  s->guard=s->skills.guard;s->evasion_bonus=tf_skill_iframe_ticks(&s->skills);
  /* Decision37/39 GU component mapping; no Frontier Drawing Arts/SR level
   * exists on the base GU hunter. W7b can use the full source predicate. */
  s->common.extender=tf_source_extender(s->skills.extender,0,0,0);
  s->common.runner_scale=tf_skill_dash(&s->skills);
  if(s->charge.active&&!(s->enabled&&s->group==1u&&tf_kenbu_action(s->action)))tf_charge_clear_kenbu(&s->charge);
  if(!host.sample||!host.sample(s,&sample)){miss(TF_MECH_SAMPLE);return 0;}
  sample.focus=s->skills.focus;tf_gauge_tick(g,*(const float *)data,&sample);push(s);return 1;
 }
 if(k==TF_MOTION){
  if(g->action_generation!=s->generation){
   unsigned previous=s->charge.last_action;
#ifdef WP_TF_COMBAT_TEST
   int remote=tf_owner_remote(s);
   if(!remote){
#endif
   if((s->action==127||s->action==128||s->action==129)&&!s->charge.paid&&
      (previous==87||previous==91||previous==92||previous==93||previous==140)){
    tf_gauge_spend(g,500);push(s);
   }
   if(s->action==57||s->action==137||s->action==138){if(g_tf_combat.kenbu_entries!=0xffffffffu)g_tf_combat.kenbu_entries++;}
   else if(s->action==58){if(g_tf_combat.kaihou_entries!=0xffffffffu)g_tf_combat.kaihou_entries++;}
#ifdef WP_TF_COMBAT_TEST
   }
#endif
   tf_charge_enter(&s->charge,previous,s->action);s->charge.last_action=s->action;
   g->action_generation=s->generation;tf_gauge_sync(g);
  }return 1;
 }
 if(k==18){g->ex=(int)s->ex;return 1;} /* engine already spent exactly500 */
 if(k==19){tf_gauge_mode(g,s->mode);return 1;}
 if(k==20||k==21){tf_gauge_pile(g,k==21,p);s->left=g->left;s->right=g->right;return 1;}
 if(k>=3&&k<=10){
  const TfEvent *event=data;unsigned hit=event?event->hit_ref:p;
  /* W16b/C: all 207 source hit events use id==3; alternate across both native
   * cAttackParam slots (+0x3020/+0x30d8), preferring an inactive slot so
   * simultaneous dual-hand hits never clobber slot 0. */
  unsigned s0_live=s->owner?FIELD(uint8_t,s->owner+0x3020,5):0;
  unsigned s1_live=s->owner?FIELD(uint8_t,s->owner+0x30d8,5):0;
  unsigned slot=!s0_live?0u:!s1_live?1u:(unsigned)(s->arm_slot^1u);
  s->arm_slot=(uint8_t)slot;
  TfHitStats stats;
  if(!tf_hit_stats_action(hit,s->action,g->packed,g->buff!=0,&s->skills,&stats)){s->fault=1;return 0;}
  /* C: 0x11204380 increments swing BEFORE 0x11205870 reads mhfdat+0x95c[swing-1],
   * then 0x11334460 applies EX buff 1.05x (12/14/16/23 across swings 1..4/5..8/9..12/13+).
   * D103: Kenbu flurry scaled by 0.797x via tf_balance_action_mv. */
  if(s->charge.active&&hit>=79u&&hit<=90u){
   if(s->charge.swing<255u)s->charge.swing++;
   stats.mv=tf_balance_action_mv_mode(s->action,s->mode,tf_kenbu_swing_mv(s->charge.swing,g->buff!=0));
  }
  if(!tf_shapes_ready()||!host.arm||!host.arm(s,slot,hit,&stats,event)){miss(TF_MECH_ARM);return 0;}
  if(!tf_hit_armed(s,slot,hit,&stats)){miss(TF_MECH_ARM);return 0;}
  return 1;
 }
 return 0;
}
int tf_mechanics_extra(struct tf_state *s,unsigned k,unsigned p,const void *data)
{
 (void)k;(void)p;(void)data;unsigned a=s->action;
 if(s->group!=1)return 0; /* generation5 common action IDs share this range */
 if(!(a==46||a==59||a==87||a==94||a==91||a==92||a==93||a==140||a==57||a==58||a==137||a==138||(a>=118&&a<=126)))return 0;
 const TfStep *step=&tf_steps[tf_actions[a].step0+s->sample.step];
 float advance=MS_MOT_SPEED(s->owner)*2.0f;
 /* Source11337950 assigns the charge playback rate after motion advancement.
  * W6 reads this native field on the following source tick (not twice here). */
 if(a==46||a==59||a==87||a==94||a==91||a==92||a==93||a==140){
  if(s->owner){MS_MOT_SPEED(s->owner)=tf_skill_charge(&s->skills);s->charge.speed_dirty=1;}
 }
 TfChargeSample sample={s->group,a,step->motion,s->sample.loop,s->sample.stall,s->sample.active,1,
  s->sample.frame,s->motion.is_blending?0:advance,s->motion.end_frame,s->motion.loop_start,s->motion.is_looping,s->ex_armed};
 unsigned target=tf_charge_update(&s->charge,&s->gauges,&sample,tf_skill_charge(&s->skills));push(s);
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): remote Kenbu 57/125 must not self-exit to 58 on unmirrored EX==0; follow netPlAction. */
 if(target&&!tf_owner_remote(s))tf_start(s,target);
#else
 if(target)tf_start(s,target);
#endif
 return 1;
}
int tf_mechanics_hit(struct tf_state *s,unsigned hit,unsigned count,unsigned hz,unsigned sum,unsigned bonus,unsigned target)
{
 if(!s||hit>=117||bonus>1||!count||count>256||!sum||sum>65280||hz>255)return 0;
 int fill=tf_gauge_hit_fill(count,hz,sum,bonus,s->gauges.mode);
 tf_gauge_fill(&s->gauges,fill,0,s->skills.focus);
 if(hit>=79u&&hit<=90u&&target<2u)tf_kenbu_contact(&s->charge,target);
 else if((hit==91u||hit==114u)&&target<2u){
  unsigned mv=tf_kenbu_kaihou_contact(&s->charge,target);
  if(mv&&(!host.kaihou||!host.kaihou(s,mv)))miss(TF_MECH_KAIHOU);
 }
 push(s);return 1;
}
void tf_mechanics_evade(struct tf_state *s,unsigned power,unsigned ex_success)
{if(!s)return;tf_gauge_fill(&s->gauges,tf_gauge_evade_fill(power),1,s->skills.focus);if(ex_success)tf_gauge_buff(&s->gauges);push(s);}
void tf_mechanics_kyomei(struct tf_state *s,unsigned parts)
{if(s){tf_gauge_kyomei(&s->gauges,parts);push(s);}}
void tf_gauges_register(void)
{for(unsigned k=18;k<=21;k++)tf_register(k,callback);tf_register(TF_TICK,callback);tf_register(TF_MOTION,callback);}
void tf_mechanics_init(void)
{tf_gauges_register();for(unsigned k=3;k<=10;k++)tf_register(k,callback);tf_register(TF_EXTRA,tf_mechanics_extra);}
#endif
