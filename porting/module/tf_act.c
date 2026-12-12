/* Independent final-ZZ table engine: 10a67790/10a68510/11342930. */
#include "tf_engine.h"
#ifdef WP_TF_COMBAT_TEST
#include "tf_combat.h"
#endif
static tf_callback hooks[TF_HOOK_COUNT];
static tf_callback host;
static tf_entry_gate entry_gate;
void tf_set_entry_gate(tf_entry_gate fn){entry_gate=fn;}
int tf_can_start(struct tf_state *s,unsigned group,unsigned action)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_ENTRY))return 0;
#endif
 uint32_t gen=s->generation;return (!entry_gate||entry_gate(s,group,action))&&s->generation==gen;
}
void tf_set_host(tf_callback fn){host=fn;}
void tf_register(unsigned kind,tf_callback fn) { if(kind<TF_HOOK_COUNT)hooks[kind]=fn; }
int tf_notify(struct tf_state *s,unsigned k,unsigned p,const void *data)
{
 if(k>=TF_HOOK_COUNT){s->fault=1;return 0;}
 uint32_t gen=s->generation;
 int serviced=hooks[k] ? hooks[k](s,k,p,data):0;
 if(s->generation!=gen)return 1;
 if(host && host(s,k,p,data))serviced=1;
 if(serviced)return 1;
 if(s->missed[k]!=0xffffffffu)s->missed[k]++;
 return 0;
}
void tf_reset(struct tf_state *s,uint8_t *owner)
{
 for(unsigned i=0;i<sizeof *s;i++)((uint8_t *)s)[i]=0;
 s->owner=owner;s->action=0xffff;s->buffered=-1;s->stamina=450;s->evade_cost=75;
 s->direction.second_side=-1;s->direction.ground_class=-1;
 s->gauges.fill_enabled=1;
 s->common.buffered=-1;s->common.runner_scale=1;
 s->physics.air.action=0xffff;s->physics.air.bounces=3;s->physics.air.switches=1;
}
void tf_interrupt(struct tf_state *s)
{
 /* Invalidate delayed tasks BEFORE invoking cleanup; a cleanup may reenter. */
 s->generation++;s->pending=0;s->logical_pending=0;s->enabled=0;s->buffered=-1;
 s->common.active=0;s->common.buffered=-1;
 uint32_t gen=s->generation;
 tf_notify(s,TF_CLEANUP,0,0);
 if(s->generation!=gen)return;
 for(unsigned i=0;i<2;i++)s->owned[i].active=0;
 for(unsigned i=0;i<3;i++)s->history[i].phase=0;
 s->armor_keep=s->iframe_keep=s->gp=s->launch_pending=0;
}
static int enter_step(struct tf_state *s,unsigned step)
{
 const TfAction *a=&tf_actions[s->action];
 if(step>=a->nsteps)return 0;
 const TfStep *p=&tf_steps[a->step0+step];
 s->sample.step=step;s->sample.loop=0;s->sample.frame=p->start_frame;
 s->sample.active=0;s->sample.stall=0;s->sample.ended=0;s->sample.counter_valid=1;s->sample.counter=0;
 tf_clock_queue(&s->motion,step,p->blend,p->start_frame,0,0,0);
 if(p->kind<=2)return tf_dispatch(s,p->motion);
 uint32_t gen=s->generation;
 tf_notify(s,TF_MOTION,step,p);
 return gen==s->generation;
}
int tf_start(struct tf_state *s,unsigned action)
{
 if(action>=TF_ACTION_COUNT || !tf_actions[action].nsteps){s->fault=1;tf_notify(s,TF_FAULT,action,0);return 0;}
 if(!tf_can_start(s,1,action))return 0;
 unsigned preserve=s->ex_armed && action==87 && (s->action==91||s->action==92||s->action==93||s->action==140);
 uint8_t keep_post44=s->post44_step && s->group==0 && (action==140u||action==49u);
 uint32_t next_generation=s->generation+1;
 tf_interrupt(s);if(s->generation!=next_generation)return 0;
 s->group=1;s->action=action;s->enabled=1;s->ex_armed=preserve;s->post44_step=keep_post44;s->cursor=0;s->clock=0;
 for(unsigned i=0;i<TF_EVENT_WORD_CAP;i++)s->events[i]=0;
 for(unsigned i=0;i<TF_CANCEL_CAP;i++)s->windows[i]=0;
 s->air_lifted=0;s->land_end=0;if(!tf_air_action(action))s->air=0;
 return enter_step(s,0);
}
int tf_dispatch(struct tf_state *s,unsigned tag)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_ENTRY))return 0;
#endif
#ifdef WP_TF_COMBAT_TEST
 if(!tf_combat_dispatch_allowed(tag))return 0;
 if(tag==18)return tf_guard_begin(s);
#endif
 unsigned target=tag;struct tf_direction *d=&s->direction;
 if(tag>=153&&tag<=162&&d->stick&&!d->source_valid){
  s->fault=1;tf_notify(s,TF_FAULT,tag,d);return 0; /* named, unbound angle gate */
 }
 if(tag==6||tag==7||tag==160||tag==161){
  if(d->second_side<0){
   if(d->stick&&!d->source_valid){tf_notify(s,TF_FAULT,tag,0);s->fault=1;return 0;}
   target=tf_second_side(d->angle,d->stick,tag==6||tag==160);
  }else target=d->second_side;
 }else if(tag==154){if(s->stamina<s->evade_cost)return 0;target=d->stick&&(uint16_t)(d->angle+0xbfff)<0x7fff?12:11;}
 else if(tag==159){
  static const uint8_t ex[]={77,85,80,84};
  if(!d->stick)target=77;
  else if(d->ground_class>=0&&d->ground_class<4)target=ex[d->ground_class];
  else {s->fault=1;tf_notify(s,TF_FAULT,tag,0);return 0;}
 }else if(tag>=153&&tag<=162){
  static const uint16_t dirs[10][4]={{107,108,109,110},{0},{40,43,41,42},
   {114,117,115,116},{145,148,146,147},{200,200,200,200},{0},{0},{0},{149,152,150,151}};
  unsigned i=0;
  if(d->stick){if((uint16_t)(d->angle+0xa000)<0x4001)i=1;
   else if((uint16_t)(d->angle+0xe000)<0x4001)i=3;
   else if((uint16_t)(d->angle+0x6000)<0x4001)i=2;}
  target=dirs[tag-153][i];
  if(tag==153&&s->stamina<s->evade_cost)return 0;
  if(tag==153||tag==158){
   uint8_t from44=(tag==153u&&s->group==1&&s->action==44u);
   if(!tf_can_start(s,0,target))return 0;
   tf_interrupt(s);s->group=0;s->action=target;s->post44_step=from44;
   tf_notify(s,TF_FINISH,target,0);return 1;
  }
 }
 return tf_start(s,target);
}
int tf_reached(const TfTime *t,const struct tf_sample *p)
{
 if(p->step>t->step)return 1;if(p->step<t->step)return 0;
 if(t->kind==1)return 1;if(t->kind==2||!p->active)return 0;
 if(t->condition_raw>0)return p->counter_valid ? p->counter<=t->condition_raw : -1;
 if(p->loop>t->loop)return 1;if(p->loop<t->loop)return 0;
 return !p->stall && p->frame>=t->frame;
}
int tf_step_pass(struct tf_state *s)
{
 if(!s->enabled||s->group!=1||!s->sample.active)return 0;
 const TfAction *a=&tf_actions[s->action];
 if(s->sample.step>=a->nsteps){s->fault=1;return -1;}
 const TfStep *p=&tf_steps[a->step0+s->sample.step];
 if(p->kind==5)return 0;
 if(p->kind==3||p->kind==4){
  if(s->sample.loop<p->loops)return 0;
  if(p->kind==4&&(s->sample.stall||s->sample.frame<p->frame))return 0;
  if(s->sample.step+1u<a->nsteps)return enter_step(s,s->sample.step+1)?1:2;
  /* Host exit is explicit. No hold timeout or added recovery. */
  unsigned target=s->land_end?9:0;
  tf_interrupt(s);s->group=0;s->action=target;tf_notify(s,TF_FINISH,target,0);return 2;
 }
 s->fault=1;tf_notify(s,TF_FAULT,p->kind,p);return -1;
}
static void event(struct tf_state *s,const TfEvent *e)
{
 unsigned id=e->id,p=e->param;
 switch(id){
 case 0:return; /* Explicit source no-op. */
 case 1:s->air=!!(p&1);s->land_end=!!(p&2);if(s->air){s->launch_pending=1;s->air_lifted=0;}break;
 case 2:s->drawn=!!(p&255);break;
 case 3:case 4:case 5:case 6:case 7:case 8:case 9:case 10:
  if(id>=5&&s->mode!=(id-5)/2)return;break;
 case 11:s->armor=p;s->armor_keep=0;break;
 case 12:s->armor_keep=1;break;
 case 13:case 14:s->iframe=p+(id==14?s->evasion_bonus:0);s->iframe_keep=0;break;
 case 15:s->iframe_keep=1;break;
 case 16:
  if(p==0||(p==2&&s->guard<2)||(p==3&&!s->guard))s->gp=0;
  else if(p==1||(p==4&&s->guard>=2)||(p==5&&s->guard>=1))s->gp=1;
  else if(p>5){s->fault=1;tf_notify(s,TF_FAULT,p,e);}break;
 case 17:s->stamina=s->stamina>s->evade_cost?s->stamina-s->evade_cost:0;break;
 case 18:if(s->resonance<=0)s->ex=s->ex>500?s->ex-500:0;break;
 case 19:if(p<3)s->mode=p;break;
 case 20:if(p<5)s->left=p;break;
 case 21:if(p<5)s->right=p;break;
 case 22:break;
 default:s->fault=1;tf_notify(s,TF_FAULT,id,e);return;
 }
 tf_notify(s,id,p,e);
}
int tf_fire_events(struct tf_state *s)
{
 if(!s->sample.active)return 1; /* Whole queue pass is blocked, even kind1. */
 uint32_t gen=s->generation;
 const TfAction *a=&tf_actions[s->action];
 while(s->cursor<a->nevents){
  const TfEvent *e=&tf_events[a->event0+s->cursor];int r=tf_reached(&e->time,&s->sample);
  if(r<0){s->fault=1;tf_notify(s,TF_FAULT,0x208,e);return 0;}if(!r)break;
  unsigned i=s->cursor++;s->events[i/32]|=1u<<(i%32);event(s,e);
  if(s->generation!=gen)return 0;
 }
 return 1;
}
static float decay(float v,float t){return v>t?v-t:0;}
void tf_timers(struct tf_state *s,float dt)
{
 if(!(dt>=0&&dt<=120)){s->fault=1;return;}
 float tk=dt*0.5f;s->clock+=tk;s->armor=decay(s->armor,tk);
 s->iframe=decay(s->iframe,tk);s->resonance=decay(s->resonance,tk);
 tf_notify(s,TF_TICK,0,&tk);
}
static int evaluate(struct tf_state *s,float dt,uint32_t logical,unsigned guard,unsigned progress)
{
 uint32_t gen=s->generation;
 if(s->enabled&&s->group==0)return tf_common_pass(s,logical,guard);
 if(s->enabled&&s->group==2)return tf_guard_pass(s,logical,guard);
 if(!s->enabled||s->group!=1)return -1;
 if(progress&&tf_step_pass(s)==2)return -1;
 if(s->generation!=gen)return -1;
 tf_notify(s,TF_EXTRA,s->action,&dt);if(s->generation!=gen)return -1;
 if(!tf_fire_events(s))return -1;
 if(s->armor_keep&&s->armor<4)s->armor=4;if(s->iframe_keep&&s->iframe<2)s->iframe=2;
#ifdef WP_TF_COMBAT_TEST
 /* W29 (MP2): remote hunters never cancel on local pad/release bits; follow netPlAction. */
 if(tf_owner_remote(s))return 0;
#endif
 return tf_cancel_pass(s,logical,guard);
}
int tf_visit(struct tf_state *s,float dt,uint32_t logical,unsigned guard,unsigned progress)
{
 uint32_t gen=s->generation;tf_timers(s,dt);
 return gen==s->generation?evaluate(s,dt,logical,guard,progress):-1;
}
unsigned tf_source_advance(struct tf_state *s,float dt,uint32_t input,unsigned guard,float speed,unsigned freeze)
{
 if(!(dt>=0&&dt<=120)){s->fault=1;return 0;}
 s->logical_pending|=input;s->source_remainder+=dt*0.5f;unsigned n=0;
 while(s->source_remainder>=1 && s->enabled){
  s->source_remainder-=1;tf_clock_tick(&s->motion,speed,freeze);tf_clock_sample(s);
  uint32_t pressed=s->logical_pending;s->logical_pending=0;
  evaluate(s,2,pressed,guard,1);n++;
 }
 return n;
}
int tf_landing(struct tf_state *s,unsigned grounded,unsigned rising)
{
 if(!grounded){s->air_lifted=1;s->launch_pending=0;return 0;}
 if(rising||s->launch_pending||!s->air_lifted)return 0;
 s->air=0;return 37; /* 109bff60: no drawn hard landing. */
}
