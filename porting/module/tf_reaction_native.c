/* Exact whitelist adapter, deliberately empty until GU families are proved. */
#include "tf_engine.h"
#include "tf_reaction_native.h"
#ifdef WP_TF_ENGINE
#include "ms.h"
#endif
static const struct tf_reaction_family *families;
static unsigned family_count;
int tf_bind_reaction_families(const struct tf_reaction_family *p,unsigned n)
{
 if(!p||n>64)return 0;
 for(unsigned i=0;i<n;i++){
  /* 282ed8..ee8: GU group40 dispatches slot203/2b99d4. */
  if(p[i].gu_group!=0x40||p[i].gu_motion==0xffff||
    (p[i].caller_target!=26&&p[i].caller_target!=27&&p[i].caller_target!=29))return 0;
  struct tf_reaction_sample r={0};r.drawn=1;r.source_motion=p[i].source_motion;r.queued_start=0;
  if(!tf_reaction_motion(&r))return 0;
  for(unsigned j=0;j<i;j++)if(p[i].gu_group==p[j].gu_group&&p[i].gu_action==p[j].gu_action&&p[i].gu_motion==p[j].gu_motion)return 0;
 }
 families=p;family_count=n;return 1;
}
int tf_native_reaction_target(struct tf_state *s,const struct tf_native_reaction_observation *o)
{
 if(!s||!o||s->enabled||!o->drawn||!o->input_eligible||
   (!o->remote&&!o->step_pressed)||o->gu_group!=0x40)return -1;
#ifdef WP_TF_ENGINE
 /* A typed observation does not waive current owner/native-key validation. */
 if(!s->owner||wp_tf_find(s->owner)!=s||FIELD(uint16_t,s->owner,0x2506)!=o->gu_group||
   FIELD(uint16_t,s->owner,0x250a)!=o->gu_action||CUR_MOTION(s->owner)!=o->gu_motion)return -1;
#endif
 const struct tf_reaction_family *f=0;
 for(unsigned i=0;i<family_count;i++)if(o->gu_group==families[i].gu_group&&
  o->gu_action==families[i].gu_action&&o->gu_motion==families[i].gu_motion){f=families+i;break;}
 if(!f){tf_notify(s,TF_COMMON,TF_COMMON_REACTION_UNMAPPED,o);return -1;}
 struct tf_reaction_sample r={0};
 r.source_motion=f->source_motion;r.caller_target=f->caller_target;r.low_only=f->low_only;
 r.queued_start=o->queued_start;r.drawn=o->drawn;r.motion_loaded=o->motion_loaded;r.blending=o->blending;
 r.input_eligible=o->input_eligible;r.step_pressed=o->step_pressed;r.remote=o->remote;
 r.remote_step_down=o->remote_step_down;r.remote_alternate=o->remote_alternate;
 r.frame=o->frame;r.height=o->height;r.floor=o->floor;r.stamina=s->stamina;r.evade_cost=s->evade_cost;
 return tf_reaction_target(&r);
}
