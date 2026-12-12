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
 /* C: exact hunter branches 0x169554..0x169648. 0x27c6f8(p) tests bit 2 of
  * [p+0x13cc] (1 = Prowler, 0 = Hunter). Only normal hunters (selector 0
  * with flags&0x20, or selector 2 with source==0 and flags&0x200020) enter;
  * Prowler/Palico paths (selector 3, source 3, 0x27c6f8!=0) return 0. */
 unsigned selector=FIELD(uint8_t,a,0x10),flags=FIELD(uint32_t,a,0x30);
 if(selector==0){if(!(flags&0x20))return 0;p=FIELD(uint8_t *,a,0xc);}
 else if(selector==2){
  unsigned source=FIELD(uint8_t,a,0x6e);
  if(source!=0||!(flags&0x200020))return 0;
  p=FIELD(uint8_t *,a,0x70);
 }else return 0;
 if(!p||FN(int (*)(void *),0x27c6f8)(p)!=0)return 0;
 uint8_t *mgr=*(uint8_t **)MAIN(0x1885b58);
 unsigned is_player=0;
 for(unsigned i=0;mgr&&i<MS_PLAYERS;i++)is_player|=(FIELD(uint8_t *,mgr,0x1c+4*i)==p);
 if(!is_player)return 0;
 /* W8 bonus applies BEFORE Tonfa Combo, to all validated real hunter owners. */
 int bonus=0;uint32_t token=0,incarnation=0;
 if(owner_map){
  if(owner_map(p,&token,&incarnation)&&token&&incarnation)bonus=tf_body_raw_bonus(token,incarnation);else miss(1);
 }else miss(0);
 if(bonus!=0&&bonus!=25){miss(1);bonus=0;}
 struct tf_state *s=wp_hunter_kind(p)==WP_TONFA?wp_tf_find(p):0;
 unsigned bars=s?s->gauges.packed/3:0;
 if(!bonus&&!s)return 0; /* Non-Tonfa without W8 aura: native path is byte-identical. */
 uint8_t *info=FIELD(uint8_t *,p,0x13c4);if(!info)return 0;
 int raw=FIELD(int16_t,info,0x320);
 raw+=bonus;
 if(s&&bars)raw=tf_combo_raw(raw,bars);
 /* D104a/D109: continuous Tonfa mode raw scale (Short +4%, Long +11% total); MS/other weapons untouched. */
 if(s)raw=(raw*(s->mode==2u?111:104)+50)/100;
 /* hook_codegen frame: regs=SP+264; saved d0 starts SP+128 => -136.
  * Restoring the complete VFP frame then exposes precisely this s0 result. */
 *(float *)((uint8_t *)r-136)=(float)raw/100.0f;
 return 1;
}
#endif
