/* Literal source guards. No native reaction-number equivalence is assumed. */
#include "tf_reaction.h"
int tf_reaction_motion(const struct tf_reaction_sample *r)
{
 if(!r->drawn)return 0;
 switch(r->source_motion){
 case 0xcd:case 0xd0:case 0xd5:case 0xd6:case 0xdb:case 0xdc:case 0x11b:return 1;
 case 0xce:case 0xd1:case 0x119:case 0x11a:
  return r->motion_loaded?(r->blending||r->frame<26):r->queued_start<26;
 case 0xd7:return r->motion_loaded?(r->blending||r->frame<12):r->queued_start<12;
 case 0x120:case 0x121:return r->motion_loaded?(r->blending||r->frame<10):r->queued_start<10;
 default:return 0;
 }
}
int tf_reaction_target(const struct tf_reaction_sample *r)
{
 if(!r->input_eligible||!tf_reaction_motion(r)||r->stamina<r->evade_cost)return -1;
 /* Source remote guards differ from a local button request. */
 if(r->remote){if(r->remote_alternate||r->remote_step_down)return -1;}
 else if(!r->step_pressed)return -1;
 /* Source25 still has no proved Tonfa producer; do not enable that root. */
 if(r->caller_target!=26&&r->caller_target!=27&&r->caller_target!=29)return -1;
 if(r->height<r->floor+150)return r->caller_target;
 return r->low_only?-1:26;
}
