#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_engine.h"
#include "tf_raw.h"
#include "tf_procs.h"
static TfRawOwnerMap owner_map;
static uint32_t missing[2];
void tf_raw_bind(TfRawOwnerMap map){owner_map=map;}
uint32_t tf_raw_missing(unsigned k){return k<2?missing[k]:0;}
static void miss(unsigned k){if(missing[k]!=0xffffffffu)missing[k]++;}
int wp_tf_raw_dispatch_c(uint32_t *r)
{
 uint8_t *a=(uint8_t *)(uintptr_t)r[R0],*p=0;
 /* C: exact owner/scaling branches169554..1696bc. Monster/fixed/default
  * getters retain their original continuation, including the1.0 fallback. */
 unsigned selector=FIELD(uint8_t,a,0x10),flags=FIELD(uint32_t,a,0x30);
 unsigned alternate=0,maximum=0;
 if(selector==0){if(!(flags&0x20))return 0;p=FIELD(uint8_t *,a,0xc);alternate=!!(FIELD(uint8_t,a,0x32)&0x10);}
 else if(selector==3){p=FIELD(uint8_t *,a,0xc);alternate=!!(FIELD(uint8_t,a,0x32)&0x10);}
 else if(selector==2){
  unsigned source=FIELD(uint8_t,a,0x6e);
  if((source!=0&&source!=3)||!(flags&0x200020))return 0;
  p=FIELD(uint8_t *,a,0x70);alternate=!!(flags&0x100000);maximum=!alternate&&!!(flags&0x200000);
 }else return 0;
 if(!p||FN(int (*)(void *),0x27c6f8)(p)!=1)return 0;
 /* W8 bonus applies BEFORE Tonfa Combo, to all validated real owners. */
 int bonus=0;uint32_t token=0,incarnation=0;
 if(owner_map){
  if(owner_map(p,&token,&incarnation)&&token&&incarnation)bonus=tf_body_raw_bonus(token,incarnation);else miss(1);
 }else miss(0);
 if(bonus!=0&&bonus!=25){miss(1);bonus=0;}
 struct tf_state *s=wp_hunter_kind(p)==WP_TONFA?wp_tf_find(p):0;
 unsigned bars=s?s->gauges.packed/3:0;
 if(!bonus&&!bars)return 0; /* Unmodified native path is byte-identical. */
 uint8_t *info=FIELD(uint8_t *,p,0x13c4);if(!info)return 0;
 int raw=FIELD(int16_t,info,alternate?0x328:0x320);
 if(maximum){int other=FIELD(int16_t,info,0x328);if(other>raw)raw=other;}
 raw+=bonus;
 if(s&&bars)raw=tf_combo_raw(raw,bars);
 /* hook_codegen frame: regs=SP+264; saved d0 startsSP+128 => -136.
  * Restoring the complete VFP frame then exposes precisely this s0 result. */
 *(float *)((uint8_t *)r-136)=(float)raw/100.0f;
 return 1;
}
#endif
