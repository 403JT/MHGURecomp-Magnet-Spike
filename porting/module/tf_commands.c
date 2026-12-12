/* Source four-latch arbitration; GU command rows retain their source index. */
#include "tf_engine.h"
#ifdef WP_TF_COMBAT_TEST
#include "tf_combat.h"
#endif
int tf_condition(const struct tf_state *s,unsigned id)
{
 switch(id){
 case 0:case 7:case 21:case 22:case 23:return 2;
 case 1:return s->stamina>=s->evade_cost?2:1;
 case 2:case 17:return s->mode==0?2:0;
 case 3:case 18:return s->mode==2?2:0;
 case 4:case 5:case 6:case 8:case 9:case 10:case 11:case 12:case 13:return 0;
 case 14:case 19:return s->ex_armed?2:0;
 case 15:case 16:case 20:return s->ex>=500||s->resonance>0?2:0;
 case 24:return s->stamina>=s->evade_cost?2:0;
 default:return -1;
 }
}
/* D92 + D107 + D108 targeted exit-timing delays (source 60 Hz frames):
 * D92: +12 f on Charge/Thrust Lv2-3 finishers (89/90/96/97/131/132),
 *      +9 f on Air Combo 3 (54) step-0 exits, +8 f on Special 5 Throw & Spin (69/21) end exits.
 * D107: +12 f on Long Basic 5 Charge Lv3 (51/135). Basic pokes untouched.
 * D108: +14 f on Mode Switch (35/39) -> attack (14/19; 0 f on step/jump/EX/Kenbu);
 *       +36 f on 140->98/127 and +34 f on 49->64/65/66 ONLY when step cancelled
 *       Continuous Pile Thrust 44 (0 f on plain step, double-step, or other moves).
 * D117: all three D106 air re-entry waits (40..43/114..117, 149..152, 34) removed;
 *       those actions return to their raw gen42 (v0.3.0-beta.1) cancel timing (0 f delay). */
static unsigned tf_exit_delay_frames(const struct tf_state *s,unsigned action,const TfCancel *c)
{
 if(c->go_open.kind!=0)return 0;
 if(action==89||action==90||action==96||action==97||action==131||action==132||action==51||action==135)
  return c->go_open.frame>0?12u:0u;
 if(action==54)
  return (c->go_open.step==0&&c->go_open.frame>0)?9u:0u;
 if(action==69||action==21)
  return c->go_open.frame>=100?8u:0u;
 if((action==35||action==39)&&c->go_open.step==0)
  return (c->next==14||c->next==19)?14u:0u;
 if(s->post44_step&&action==140&&c->go_open.step==0)
  return (c->next==98||c->next==127)?36u:0u;
 if(s->post44_step&&action==49&&c->go_open.step==0)
  return (c->next==64||c->next==65||c->next==66)?34u:0u;
 return 0u;
}
int tf_cancel_pass(struct tf_state *s,uint32_t input,unsigned guard)
{
 if(!s->sample.active)return -1;
 const TfAction *a=&tf_actions[s->action];
 unsigned threshold=s->buffered>=0?tf_cancels[a->cancel0+s->buffered].priority+1u:0;
 uint32_t available=0,active=0;int status[TF_CANCEL_CAP];
 for(unsigned i=0;i<a->ncancels;i++){
  const TfCancel *c=&tf_cancels[a->cancel0+i];
  unsigned delay=tf_exit_delay_frames(s,s->action,c);
  unsigned delay_bo=delay&&c->buffer_open.kind==0&&c->buffer_open.step==c->go_open.step&&c->buffer_open.frame==c->go_open.frame;
  const TfTime *ts[]={&c->buffer_open,&c->buffer_close,&c->go_open,&c->go_close};
  for(unsigned n=0;n<4;n+=2){
   unsigned j=(s->windows[i]&(1u<<n))?n+1:n;
   if(!(s->windows[i]&(1u<<j))){
    TfTime adj=*ts[j];
    if(delay&&(j==2||(j==0&&delay_bo)))adj.frame=(uint16_t)(adj.frame+delay);
    int r=tf_reached(&adj,&s->sample);
    if(r<0){s->fault=1;tf_notify(s,TF_FAULT,0x208,ts[j]);return -1;}
    if(r)s->windows[i]|=1u<<j;}
  }
  int x=status[i]=tf_condition(s,c->condition);
  if(x<0){s->fault=1;tf_notify(s,TF_FAULT,c->condition,c);return -1;}
#ifdef WP_TF_COMBAT_TEST
  if(c->input!=22&&!tf_combat_dispatch_allowed(c->next)){x=status[i]=0;}
#endif
  if(x)available|=1u<<c->input;
  if(x==2&&c->priority>=threshold&&(s->windows[i]&3)==1)active|=1u<<c->input;
 }
#ifdef WP_TF_COMBAT_TEST
 if(guard&&(active&(1u<<22))){
  unsigned can_ex=0;
  for(unsigned i=0;i<a->ncancels;i++){
   const TfCancel *c=&tf_cancels[a->cancel0+i];
   if((c->input==21||c->input==23)&&tf_combat_dispatch_allowed(c->next)){can_ex=1;break;}
  }
  if(can_ex)s->ex_armed=1;
 }
#else
 if(guard&&(active&(1u<<22)))s->ex_armed=1;
#endif
 if(!s->ex_armed)input&=~((1u<<21)|(1u<<23));
 /* Frontier 0x1132842c..0x11328434 (FUN_11328310 -> 0x10a99840): logical input 0
  * (Step) is gated out when stamina < evade_cost (75 * constitution). */
 if(s->stamina<s->evade_cost)input&=~(1u<<0);
 if(active&(1u<<12))input|=1u<<12;
 if(s->ex_armed&&(active&(1u<<23)))input|=1u<<23;
 static const uint8_t order[]={23,12,1,0,9,13,14,15,16,18,24,25,8,6,2,21,4,7,3,19,5,10,11,20};
 int chosen=-1;
 for(unsigned i=0;i<sizeof order;i++)if(input&available&active&(1u<<order[i])){chosen=order[i];break;}
 for(unsigned i=0;i<a->ncancels;i++){
  const TfCancel *c=&tf_cancels[a->cancel0+i];
  if(c->input==chosen&&c->priority>=threshold&&(s->windows[i]&3)==1&&status[i]==2)s->buffered=i;
 }
 if(s->buffered>=0){unsigned i=s->buffered;const TfCancel *c=&tf_cancels[a->cancel0+i];
  if(tf_condition(s,c->condition)==2&&(s->windows[i]&12)==4){unsigned next=c->next;
   if(tf_dispatch(s,next))return next;
#ifdef WP_TF_COMBAT_TEST
   s->buffered=-1;
#endif
  }
 }
 return -1;
}
uint32_t tf_translate(const struct tf_pad *p)
{
 unsigned r=p->r_option?0x800:0x40,zr=p->r_option?0x40:0x800,h=p->held,t=p->trig;
 unsigned rh=!!(h&r),chord=!!(p->combo&0x40);
 uint32_t out=0;
 /* Chords consume single attacks even if the requested move cannot execute. */
 if(chord || ((h&0x120)==0x120&&(t&0x120)))out=1u<<(rh?19:5);
 else if(t&zr){
  /* D115: EX Evade is single-button ZR (0x65fa04(), inverse of 0x65f93c() Guard);
   * R+Y is retired. 18 is undirected EX; 13..16 source direction-specific requests.
   * Decision 56 (FUN_113280d0): centred stick (<80) defaults to Forward EX (18 | 13). */
  unsigned i=13;
  if(p->magnitude>=80){
   unsigned a=p->angle;
   i=(uint16_t)(a+0x2000)<0x4000?13:
    (uint16_t)(a+0xa000)<0x4000?14:(uint16_t)(a+0xe000)<0x4000?16:15;
  }
  out=(1u<<18)|(1u<<i);
 }else if(rh&&(t&0x20))out=1u<<6;
 else if(rh&&(t&0x100))out=1u<<7;
 else if(rh&&(t&0x80))out=1u<<1;
 else if(!chord&&(t&0x20))out=1u<<2;
 else if(!chord&&(t&0x100))out=1u<<3;
 else if(t&0x80)out=1u<<0;
 else if(rh)out=1u<<8;
 else if(t&0x10)out=1u<<9;
 /* Source held/release queries, disjoint from physical press arbitration. */
 if(!(h&0x20))out|=(1u<<4)|(1u<<21);
 if(!(h&r))out|=1u<<20;
 return out;
}
static int dash_step(struct tf_state *s,unsigned mag,uint16_t angle)
{
 unsigned claimed=0;
 for(unsigned i=0;i<3;i++){
  struct tf_history *r=&s->history[i];unsigned state=r->phase;uint16_t d=angle-r->angle;
  if(!state&&mag<48)state=1;
  if(state==1&&mag>=80){if(claimed){r->phase=0;continue;}
   r->angle=angle;r->magnitude=mag;r->timer=12;state=2;claimed=1;d=0;}
  if(state==2){
   if(mag<48||(d>0x6fff&&d<0x9001)){r->timer=12;state=3;}
   else {if(r->magnitude<mag){r->angle=angle;r->magnitude=mag;}
    if((uint16_t)(d+0xcfff)<0x9fff){r->phase=0;continue;}
    if(r->timer)r->timer--;else state=0;r->phase=state;continue;}
  }
  if(state==3){
   if(mag>=80&&(d<0x7000||d>0x9000)){r->timer=6;state=4;}
   else {if(r->timer)r->timer--;else state=mag<48;r->phase=state;continue;}
  }
  if(state==4){
   if(mag>=80){if((uint16_t)(d+0xefff)>0xcffe){
     for(unsigned j=0;j<3;j++)s->history[j].phase=0;return 1;}
    if((uint16_t)(d+0xcfff)<0x9fff){r->phase=0;continue;}}
   if(mag<48)state=1;else if(r->timer)r->timer--;else state=0;
  }
  r->phase=state;
 }
 return 0;
}
int tf_dash_tick(struct tf_state *s,const struct tf_pad *p,float dt)
{
 if(!p->drawn||!p->eligible){for(unsigned i=0;i<3;i++)s->history[i].phase=0;s->dash_remainder=0;return 0;}
 s->dash_remainder+=dt*0.5f;unsigned triggered=0;
 while(s->dash_remainder>=1){s->dash_remainder-=1;triggered|=dash_step(s,p->magnitude,p->angle);}
 return triggered;
}
const TfCommandTable *tf_table(unsigned action,unsigned step,unsigned style)
{
 /* 207 steps, six equal-Extreme lists. Stable source row positions. */
 if(action>=153||step>=tf_actions[action].nsteps||style>=6)return 0;
 return &tf_command_tables[(tf_actions[action].step0+step)*6+style];
}
unsigned tf_common_table(unsigned slot,unsigned k,unsigned drawn,unsigned group)
{
 switch(slot){
 case 392:return group==2?2001:2000;case 398:return 2010;case 404:return 2011;
 case 412:return drawn?2015:2014;case 405:return k==4||k==5?(drawn?2015:2014):k==1?2013:2012;
 case 406:return k<=2?2034+k:0;case 407:return k==1||k==2?2019:2018;
 case 408:switch(k){case 0:return drawn?2024:2023;case 1:return 2023;case 2:return drawn?2021:2020;
  case 3:return drawn?2026:2025;case 4:return drawn?2028:2027;}return 0;
 case 413:return 2017;case 414:return 2037;case 415:return k<=2?2030+k:0;
 case 416:return drawn?2046:2045;default:return 0;
 }
}
void tf_indirect(unsigned k,unsigned moving,unsigned airborne,unsigned guard,uint16_t out[3])
{
 /* Native indices retain common draws; attack/guard entries are Tonfa-only. */
 out[0]=1;out[1]=0;out[2]=0;
 if(k>8)k=8;
 if((k==2||k==4)&&!airborne){out[0]=0x10;out[1]=18;return;}
 if(airborne&&k==5){out[0]=0x10;out[1]=52;return;}
 if(k==0||k==1){if(moving){out[0]=0x10;out[1]=0;}else out[1]=1;}
 if(k==3){out[0]=0x10;out[1]=guard?18:5;}
}
