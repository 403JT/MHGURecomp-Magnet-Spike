#include "tf_hits.h"
#include "tf_gauges.h"
#include "tf_hit_data.inc"
/* BAL2 (D100/D103): domain 0 = global MV (0.96x), domain 1 = KO (0.55x). */
int tf_balance(unsigned domain,int value)
{
 if(value<=0)return value;
 if(domain==0u)return (value*96+50)/100;
 if(domain==1u)return (value*55+50)/100;
 return value;
}
/* D103/D104a/D106/D107 per-move MV multipliers applied once to unscaled base MV (no double rounding). */
int tf_balance_action_mv_mode(unsigned action,unsigned mode,int value)
{
 if(value<=0)return value;
 unsigned milli=960u;
 if(action==57u||action==137u||action==138u||(action>=118u&&action<=126u))milli=797u;
 else if(action==69u||action==21u)milli=(mode==2u)?493u:580u; /* D104a: Long-only 0.85x on Throw & Spin */
 else if(action==19u||action==65u||action==24u)milli=1390u;
 else if(action==68u||action==44u)milli=1130u; /* D103: Short Pile 68/44 stays 1.13x */
 else if(action==17u)milli=700u; /* D107: Pile 1 from Special 4 only */
 else if(action==20u||action==61u)milli=620u; /* D107: Special 4 weave trim */
 else if(action==22u||action==70u)milli=368u; /* D107/D108: Special 6 backflip trim (7+7=14) */
 else if(action==74u)milli=640u; /* D108: Special 6 follow-up trim (9 MV) */
 else if(action==51u)milli=800u; /* D107: Long Basic 5 Charge Lv3 trim (88 MV) */
 else if(action==135u)milli=560u; /* D108: Long EX Basic 5 Charge Lv3 trim (62+31=93 MV) */
 else if(action==75u||action==77u||action==136u)milli=294u; /* D108: Ground EX Evade Fwd/chain (10 MV) */
 else if(action==80u)milli=417u; /* D108: Ground EX Evade Back (10 MV) */
 else if(action==84u||action==85u)milli=500u; /* D108: Ground EX Evade Left/Right (10 MV) */
 else if(action>=52u&&action<=54u)milli=620u; /* D106: Air Combo 1-3 lighter */
 else if(action==55u)milli=1250u; /* D106: Long Air Finisher Spin Drop heavier (15+15=30) */
 else if(action==56u)milli=1714u; /* D106: Short Air Finisher Glide Kick heavier (24) */
 else if(action>=149u&&action<=152u)milli=313u; /* D106: Air EX Evade (5+5=10) */
 return (int)(((uint32_t)value*milli+500u)/1000u);
}
int tf_balance_action_mv(unsigned action,int value)
{return tf_balance_action_mv_mode(action,0u,value);}
int tf_hit_stats_action(unsigned id,unsigned action,unsigned packed,unsigned buff,const TfSkills *s,TfHitStats *out)
{
 if(id>=117||packed>17||packed%3==1||!s||!out)return 0;
 const TfHit *h=&tf_hits[id];unsigned bars=packed/3;
 int mv=h->mv,ko=h->ko,weight=h->weight;
 /* C:11205050 ->11204e10, normalise percentage table THEN weight. */
 if(bars){float scale=(float)(100+5*bars)*0.01f;weight=(int)((float)weight*scale);}
 /* Decision25 maps Novice to source index2, Expert to index1. */
 if(s->artillery){unsigned tier=s->artillery>=2?1:2;mv=tf_gunnery[id][tier][0];ko=tf_gunnery[id][tier][1];}
 /* Decision23 intentionally leaves source Martial Arts kick-MV overrides out. */
 if(s->focus>0)weight=(int)((float)weight*1.15f);else if(s->focus<0)weight=(int)((float)weight*0.8f);
 mv=tf_ex_buff_value(mv,buff);
 if(buff)weight=tf_ex_buff_value(weight,1);if(weight<=0)weight=1;
 /* D100: KO x0.55 on every Tonfa hit; Long mode +1 KO per hit (was +2). */
 ko=tf_balance(1,ko);
 if(packed%3==2)ko+=1;
 int bal_mv=action==0xffffffffu?tf_balance(0,mv):tf_balance_action_mv_mode(action,packed%3u,mv);
 *out=(TfHitStats){bal_mv,ko,weight,h->raw_frames>>1,(h->raw_frames>>1)*2,
 h->raw_frames&1,h->hitstop,h->finisher,h->category==3,h->sharpness,0};
 /* Element transfer remains in the native source-flag/serializer adapter;
  *0 here means no custom element override, not an invented elemental factor. */
 return 1;
}
int tf_hit_stats(unsigned id,unsigned packed,unsigned buff,const TfSkills *s,TfHitStats *out)
{return tf_hit_stats_action(id,0xffffffffu,packed,buff,s,out);}
unsigned tf_hitstop(unsigned base,float effective,unsigned mode,unsigned kick,unsigned *slow)
{
 (void)mode;*slow=0;
 /* Decision50: no Short/Long split. Source108bde7f's2.0 override is ONLY
  * reachable through111d7ec0 / skill170 at111d7f83..93. GU has no analog.
  * Mind's Eye remains bounce prevention; it never enables this override. */
 unsigned full=effective>=1.0f?(unsigned)((float)base*2.2f):0;
 if(effective>=0.45f&&effective<1.0f)*slow=base;
 /* C: post-override atk+158 bit10000000,108be00f family. */
 if(kick)full=base;return full;
}
#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_engine.h"
static void apply(struct tf_state *s,unsigned slot)
{
 struct tf_owned *o=&s->owned[slot];uint8_t *a=s->owner+0x3020+slot*0xb8;
 unsigned ko=o->source_ko;
 /* Native KO skill is reapplied once to SOURCE KO, never repeatedly to live. */
 if(ko&&!FN(int (*)(void *),0x27b918)(s->owner)&&
  (MS_HAS_SKILL(s->owner,0xac)||MS_HAS_SKILL(s->owner,0x109)||MS_HAS_SKILL(s->owner,0x132)||FN(ms_evlvl_t,0x2864d4)(s->owner,0x28)==1))ko=(unsigned)((float)ko*1.1f);
 if(ko>255)ko=255;
 FIELD(uint8_t,a,0x56)=ko;FIELD(uint16_t,a,0x38)=o->source_mv>250?250:o->source_mv;
 FIELD(uint16_t,a,0x9c)=o->source_mv;
 /* Decision53: exhaust stays0. Decision15: mounting stays0.
  * Native 0x178418: atk+0x30 bit27 zeroes donor sharpness loss on kicks and
  * custom-cost hits without touching hitstop (Decision52: GU standard hitstop). */
 FIELD(uint8_t,a,0x59)=0;
 FIELD(uint8_t,a,0x9f)=0;
 if(o->kick||o->sharpness>0u)FIELD(uint32_t,a,0x30)|=0x08000000u;
 /* C: 0x11205870 scales Kenbu 79..90 elem/status by 0.10x (mhfdat+0x95c);
  * 0x112042c0/4320/4510 -> 0x11204796 zeroes elem/status on 105..110 & Kaihou 114.
  * D101/D111: catalog levels already store D101 0.55x element/status (tf_catalog.c);
  * keep normal hits at 200/200 (1.0x) so combat is never scaled twice (Kenbu 20/200 = 0.10x). */
 if(o->elem_scale==0u){
  FIELD(uint32_t,a,0x48)=0u;FIELD(uint32_t,a,0x4c)=0u;FIELD(uint16_t,a,0x50)=0u;
 }else if(o->elem_scale<200u){
  FIELD(uint16_t,a,0x50)=(uint16_t)(((uint32_t)o->base_elem*o->elem_scale+100u)/200u);
 }
 /* C: 0x11205956..0x11205998 re-applies positive crit (+0x80 -> 1.25x) to Kenbu
  * swings 79..90 after overriding MV, while overwriting negative crit (+0x40). */
 if(o->no_neg_crit&&FIELD(int16_t,a,0x90)<0){
  FIELD(int16_t,a,0x90)=0;FIELD(uint32_t,a,0x30)&=~0x20000u;
 }
}
int tf_hit_armed(struct tf_state *s,unsigned slot,unsigned hit,const TfHitStats *st)
{
 if(!s||slot>=2||hit>=117||!st||!tf_claim_attack(s,slot,hit))return 0;
 struct tf_owned *o=&s->owned[slot];uint8_t *a=s->owner+0x3020+slot*0xb8;
 o->packed=s->gauges.packed;o->buff=s->gauges.buff!=0;o->focus=s->skills.focus;o->artillery=s->skills.artillery;
 o->source_mv=st->mv;o->source_ko=st->ko;o->kick=st->kick;o->sharpness=st->sharpness;o->sharp_spent=0;
 o->base_elem=FIELD(uint16_t,a,0x50);
 o->elem_scale=(hit>=79u&&hit<=90u)?20u:((hit>=105u&&hit<=110u)||hit==114u)?0u:200u;
 o->no_neg_crit=(hit>=79u&&hit<=90u)?1u:0u;
 apply(s,slot);return 1;
}
int tf_hits_live_c(uint32_t *r)
{
 unsigned lr=r[LR]-MAIN_BASE;if(lr!=0x16ac74&&lr!=0x16b1b8)return 0;
 uint8_t *a=(uint8_t *)(uintptr_t)r[R0];if(!a)return 0;
 struct tf_state *s=wp_tf_find(FIELD(uint8_t *,a,0xc));if(!s||!s->enabled)return 0;
 unsigned slot=a==s->owner+0x3020?0:a==s->owner+0x30d8?1:2;if(slot>=2)return 0;
 struct tf_owned *o=&s->owned[slot];
 if(o->active&&o->generation==s->generation&&FIELD(uint8_t *,a,0xc)==s->owner&&FIELD(uint8_t *,a,0x70)==s->owner&&
  FIELD(const uint8_t *,a,0x84)==o->resource&&FIELD(uint32_t,a,0x88)==o->shape)apply(s,slot);
 return 0; /* mid-function probe always continues native liveness. */
}
#endif
