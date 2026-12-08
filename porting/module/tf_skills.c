/* S: decisions22–25,34–39. C: GU effect ids verified in raw native branches.
 * Query the effective effect bitset; composites stay explicit and auditable. */
#include "tf_skills.h"
static int any(TfSkillQuery q,void *p,const uint16_t *ids,unsigned n)
{for(unsigned i=0;i<n;i++)if(q(p,ids[i]))return 1;return 0;}
#define ANY(...) any(q,p,(const uint16_t[]){__VA_ARGS__},sizeof((const uint16_t[]){__VA_ARGS__})/2)
void tf_skills_read(TfSkills *s,TfSkillQuery q,void *p,unsigned bubbly,unsigned food)
{
 *s=(TfSkills){0};if(!q)return;
 s->focus=ANY(0x98,0x10a,0x11c,0x125)?1:q(p,0x99)?-1:0;
 s->evasion=ANY(0xa3,0x110,0x11b,0x122,0x12d)?2:ANY(0xa4,0x139)?1:q(p,0xa5)?-1:0;
 s->constitution=ANY(0x9c,0x113,0x125)?2:ANY(0x9d,0x11e,0x139)?1:q(p,0x9f)?-2:q(p,0x9e)?-1:0;
 if(bubbly&&q(p,0xa7)){s->evasion++;s->constitution++;}
 s->constitution+=food>2?2:food;
 if(s->evasion>2)s->evasion=2;if(s->constitution>2)s->constitution=2;
 s->runner=ANY(0x9a,0x11a,0x11c,0x12c,0x12e)?1:q(p,0x9b)?-1:0;
 s->sharpness=ANY(0x55,0x10c,0x11e,0x12f,0x116,0x128)?1:q(p,0x56)?-1:0;
 s->guard=ANY(0xa8,0x117,0x129)?2:q(p,0xa9)?1:0;
 s->airborne=q(p,0xc7)!=0;
 s->artillery=ANY(0xaf,0x11f)?2:q(p,0xb0)?1:0;
 s->extender=ANY(0xa6,0x10b,0x11d,0x13e);
 s->mindseye=ANY(0x57,0x12f,0x116,0x128);
}
float tf_skill_charge(const TfSkills *s){return s->focus>0?1.25f:s->focus<0?0.8333333134651184f:1.0f;}
float tf_skill_stamina(const TfSkills *s){return s->constitution>=2?0.5f:s->constitution==1?0.75f:s->constitution==-1?1.2f:s->constitution<=-2?1.35f:1.0f;}
float tf_skill_dash(const TfSkills *s){return s->runner>0?0.5f:s->runner<0?1.2f:1.0f;}
int tf_skill_iframe_ticks(const TfSkills *s){return s->evasion>=2?6:s->evasion==1?4:s->evasion<0?-3:0;}
unsigned tf_skill_bounce_ticks(const TfSkills *s,unsigned air_ex){return s->airborne?(air_ex?2:4):0;}
/* Pure observer of GU2ad328; actual requests use native2ad288 exactly once. */
int tf_skill_sharpness(const TfSkills *s,unsigned cost,unsigned bit)
{if(!cost)return 0;if(s->sharpness<0)return cost*2;
 if(s->sharpness>0){if(cost==1)return bit&1?0:1;return cost/2;}return cost;}
int tf_skill_gp(const TfSkills *s,unsigned p,unsigned previous)
{if(!p||(p==2&&s->guard<2)||(p==3&&!s->guard))return 0;
 if(p==1||(p==4&&s->guard>=2)||(p==5&&s->guard>=1))return 1;return previous;}
unsigned tf_source_extender(unsigned evade,unsigned drawing,unsigned eligible,unsigned level)
{return level<2&&(evade||(drawing&&eligible));}
#ifdef WP_TF_ENGINE
#include "ms.h"
static int native_query(void *p,unsigned id){return MS_HAS_SKILL(p,id)!=0;}
int tf_skills_native(void *p,TfSkills *s)
{
 if(!s)return 0;*s=(TfSkills){0};
 if(!p||!FIELD(void *,p,0x13c4))return 0;
 /* C: native2a6a98..f0 checks these three bubble-state masks through
  * vtable+1b4. Query state; the Bubbly skill bit alone is insufficient. */
 unsigned bubbly=0,food=0;
 if(native_query(p,0xa7)){
  typedef int (*state_t)(void *,unsigned);
  state_t state=(*(state_t **)p)[0x1b4/4];
  if(state)bubbly=state(p,0x4000)||state(p,0x8000)||state(p,0x10000);
 }
 /* Food is left to W7b's native debit route, avoiding a second application. */
 tf_skills_read(s,native_query,p,bubbly,food);
 s->evasion=FN(int (*)(void *),0x2a69dc)(p);
 /* Constitution2a5ee4 is an internal midpoint, NOT a callable tier getter.
  * Native burst-cost route remains W7b; don't invent bubble layout. */
 return 1;
}
#endif
