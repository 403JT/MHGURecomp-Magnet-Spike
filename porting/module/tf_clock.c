/* Pure Frontier channel-0 clock; P208-counter.md verified DLL contract. */
#include "tf_engine.h"
void tf_clock_queue(TfMotionClock *m,unsigned step,unsigned blend,float start,float end,float loop_start,unsigned looping)
{
 m->step_idx=step;m->blend=blend;m->start_frame=start;m->frame=start;
 m->end_frame=end;m->loop_start=loop_start;m->is_looping=!!looping;
 m->blend_rem=0;m->motion_loaded=0;m->is_blending=0;m->loop_count=0;m->ended=0;
}
void tf_clock_tick(TfMotionClock *m,float speed,unsigned freeze)
{
 if(!m->motion_loaded){
  int32_t b=(int16_t)m->blend/2;if(b<0)b=-b;
  m->motion_loaded=1;m->blend_rem=b?b+1:0;m->is_blending=b!=0;
  m->frame=m->start_frame;
 }
 if(freeze)return; /* P+418 motion-freeze; hitstop alone supplies speed=0. */
 if(m->is_blending){
  if(m->blend_rem>0)m->blend_rem--;
  if(m->blend_rem>0)return;
  m->is_blending=0;m->blend_rem=0;m->frame=m->start_frame+speed;
 }else if(!m->ended)m->frame+=speed;
 if(m->end_frame>m->start_frame&&m->frame>m->end_frame){
  if(m->is_looping&&m->end_frame>m->loop_start){
   while(m->frame>m->end_frame){m->frame=m->loop_start+(m->frame-m->end_frame);m->loop_count++;}
  }else{m->frame=m->end_frame;m->ended=1;if(!m->loop_count)m->loop_count=1;}
 }
}
void tf_clock_sample(struct tf_state *s)
{
 const TfMotionClock *m=&s->motion;
 s->sample.frame=m->frame;s->sample.step=m->step_idx;s->sample.loop=m->loop_count;
 s->sample.counter=m->blend_rem;s->sample.active=m->motion_loaded;
 s->sample.stall=m->is_blending;s->sample.counter_valid=1;s->sample.ended=m->ended;
}
