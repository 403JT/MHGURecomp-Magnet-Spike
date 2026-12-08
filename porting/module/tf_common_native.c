/* GU bridge for source common controllers. Own new file; no native patch. */
#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_common_native.h"
#include "tf_action_tags.inc"
static const struct tf_common_tag registered_tags[]={
 {107,TF_COMMON_STEP_107},{108,TF_COMMON_STEP_108},{109,TF_COMMON_STEP_109},{110,TF_COMMON_STEP_110},
 {200,TF_COMMON_DASH_200},{201,TF_COMMON_STOP_201},{9,TF_COMMON_FALL_9},{202,TF_COMMON_DASH_SHEATHE_202},
 {126,TF_COMMON_STEP_126},{127,TF_COMMON_STEP_127},{128,TF_COMMON_STEP_128},{129,TF_COMMON_STEP_129}
};
static const struct tf_common_tag *tags;
static unsigned tag_count;
int tf_bind_common_tags(const struct tf_common_tag *p,unsigned n)
{
 if(!p||n>32)return 0;
 for(unsigned i=0;i<n;i++){
  if(!tf_common_is_action(p[i].source)||p[i].gu_tag>=800||p[i].gu_tag<TF_ACTION_COUNT)return 0;
  for(unsigned j=0;j<i;j++)if(p[i].source==p[j].source||p[i].gu_tag==p[j].gu_tag)return 0;
 }
 tags=p;tag_count=n;return 1;
}
void tf_common_native_init(void){tf_bind_common_tags(registered_tags,sizeof registered_tags/sizeof *registered_tags);}
unsigned tf_common_gu_action(const struct tf_state *s)
{
 if(s->group==1)return s->action;
 if(s->group==2&&tf_guard_controller_action(s->action))return 18;
 for(unsigned i=0;i<tag_count;i++)if(tags[i].source==s->action)return tags[i].gu_tag;
 return 0xffff;
}
int tf_common_source_action(unsigned a)
{for(unsigned i=0;i<tag_count;i++)if(tags[i].gu_tag==a)return tags[i].source;return -1;}
void tf_common_native_sample(struct tf_state *s)
{
 /* 2a84d8 is the native floor test+clamp; it also mutates move state, so sample
  * its proven probe height first and let our source landing own the decision. */
 s->common.floor=MS_GROUND_Y(s->owner);
 s->common.height=FIELD(float,s->owner,0x44);
 s->common.environment_valid=0;
 TfEnvironment e;
 if(tf_physics_environment(s,&e)){
  s->common.floor=e.floor;s->common.height=e.position[1];
  s->common.grounded=e.grounded;s->common.wall_takeoff=e.wall_takeoff;
  s->common.environment_valid=1;
 }
 /* Wall takeoff remains a separately supplied, typed sample. Do not equate a
  * GU reaction number with the source wall-result tuple. */
}
int tf_common_native(struct tf_state *s,unsigned op,const void *data)
{
#ifdef WP_TF_SMOKE_TEST
 if(tf_physics_smoke_gate(s,TF_SMOKE_CALLBACK))return 0;
#endif
 uint8_t *p=s->owner;
 switch(op){
 case TF_COMMON_GUARD_FINISH:
  MS_TO_NEUTRAL(p,0,*(const unsigned *)data,0,0,0,0);return 1;
 case TF_COMMON_LOAD:{
  unsigned tag=tf_common_gu_action(s);if(tag==0xffff)return 0;
  if(!tf_native_queue_common(s,data))return 0;
  FIELD(uint8_t,p,5)=1;return 1;
 }
 case TF_COMMON_MOVE:{
  const struct tf_common_move *m=data;
  if(m->root_owner==TF_ROOT_SOURCE_PHYSICS){
   uint32_t gen=s->generation;float d[3]={m->x,m->y,m->z};
   if(!tf_physics_move(s,d)){if(s->generation==gen)tf_physics_safe_abort(s);return 0;}
   if(s->generation==gen&&s->group==0&&s->action==9){
    s->common.height=FIELD(float,p,0x44);
    TfEnvironment e;
    if(tf_physics_environment(s,&e)){
     s->common.floor=e.floor;s->common.height=e.position[1];
     s->common.grounded=e.grounded;s->common.wall_takeoff=e.wall_takeoff;
     s->common.environment_valid=1;
    }
   }
   return 1;
  }
  tf_native_root_delta(p,data);return 1;
 }
 case TF_COMMON_DODGE_COST:
  /* Native Constitution/bubble/food/juice exactly once; model is resynced. */
  MS_STAMINA(p,-150,0);s->stamina=0.5f*MS_STAMINA_NOW(p);return 1;
 case TF_COMMON_COST:{
  /* Already scaled in source units by the GU skill bridge; applying native
   * Constitution again would double-scale Runner/drain or dodge costs. */
  float cost=2.0f*(*(const float *)data);
  /* 2a3e50 burst/raw: retains native locality/juice/no-debit predicates.
   * Runner was applied by the source common controller; no Constitution. */
  FN(ms_stam_t,0x2a3e50)(p,-cost,1);s->stamina=0.5f*MS_STAMINA_NOW(p);return 1;
 }
 case TF_COMMON_IFRAME:FIELD(float,p,0x2b40)=*(const float *)data;return 1;
 case TF_COMMON_DRAW:((void (*)(void *,uint32_t))MS_VT(p,0x46c))(p,s->drawn?1u:0u);MS_DRAW_FLAG(p,0);return 1;
 case TF_COMMON_REGEN_PAUSE:
  /* A W7 stamina callback must bind the verified GU regeneration-pause field.
   * No guessed write to a nearby timer. */
  return 0;
 case TF_COMMON_FALL:{
  uint32_t gen=s->generation;tf_common_native_sample(s);
  if(!s->common.environment_valid&&s->generation==gen)tf_physics_safe_abort(s);
  return s->common.environment_valid;
 }
 default:return 0;
 }
}
#endif
