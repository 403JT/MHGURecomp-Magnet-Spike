#include "tf_shapes.h"
#include "tf_shape_data.inc"
int tf_shape_transform(const TfSourceShape *s,const float *m,float scale,float *out)
{
 if(!s||!m||!out||!(scale>0&&scale<=1000))return 0;
 for(unsigned i=0;i<16;i++)if(!(m[i]>=-1e8f&&m[i]<=1e8f))return 0;
 for(unsigned axis=0;axis<3;axis++){
  out[axis]=m[axis]*s->a[0]+m[axis+4]*s->a[1]+m[axis+8]*s->a[2]+m[axis+12];
  out[axis+4]=m[axis]*s->b[0]+m[axis+4]*s->b[1]+m[axis+8]*s->b[2]+m[axis+12];
 }out[3]=out[7]=0;out[8]=s->radius*scale;return 1;
}
#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_engine.h"
#include "tf_hits.h"
#include "tf_combat.h"
static TfShapePose pose;static uint32_t misses;
void tf_shapes_bind(TfShapePose fn){pose=fn;}
int tf_shapes_ready(void){return pose!=0;}
uint32_t tf_shapes_missing(void){return misses;}
int tf_hits_world_c(uint32_t *r,const uint8_t *record,float *out,unsigned index)
{
 if(!pose||!record||!out||(r[R0]!=1&&r[R0]!=2))return 0;
 uint8_t *a=(uint8_t *)(uintptr_t)r[R4];
 if(!a)return 0;
 struct tf_state *s=wp_tf_find(FIELD(uint8_t *,a,0xc));if(!s||!s->enabled)return 0;
 unsigned slot=a==s->owner+0x3020?0:a==s->owner+0x30d8?1:2;if(slot>=2)return 0;
 const struct tf_owned *o=&s->owned[slot];
 if(!o->active||o->generation!=s->generation||o->hit>=117||FIELD(uint8_t *,a,0x70)!=s->owner||
  FIELD(const uint8_t *,a,0x84)!=o->resource||FIELD(uint32_t,a,0x88)!=o->shape)return 0;
 unsigned set=tf_hits[o->hit].shape*8+o->packed%3;
 const uint16_t *range=tf_source_shape_sets[set];if(index>=range[1])return 0;
 const TfSourceShape *sh=&tf_source_shapes[range[0]+index];float m[16],scale;
 /* W16b/C: body-bone shapes (flags==0, kick sets 5/6/9) already carry native
  * GU player leg joints (15/16/18/19) in pl_tf01_hitsize; leave out untouched. */
 if(!(sh->flags&8u)){tf_combat_note_body_pose();return 0;}
 if(!pose(s->owner,sh->kind,sh->bone,sh->flags,m,&scale)){
  if(misses!=0xffffffffu)misses++;
  /* Safe fallback: retain GU's valid hand-frame HTS volume in out[0..8]. */
  tf_combat_note_pose_fallback(s->action,sh->kind);
  return 0;
 }
 if(!tf_shape_transform(sh,m,scale,out)){
  if(misses!=0xffffffffu)misses++;
  out[8]=0;
 }
 return 0;
}
#endif
