/* W22c: GU admission; ordinary Frontier response (decisions59/60). */
#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_engine.h"
#include "tf_guard.h"
#include "tf_guard_native.h"
volatile uint32_t g_tf_guard_proof;
struct tf_guard_stats g_tf_guard;
static void count(uint32_t *p){if(*p!=0xffffffffu)++*p;}
void tf_guard_native_init(unsigned bound)
{
 g_tf_guard_proof=0;
#ifdef WP_TF_COMBAT_TEST
 if(bound)g_tf_guard_proof=TF_GUARD_REGULAR|TF_GUARD_GP;
#else
 (void)bound;
#endif
}
unsigned tf_guard_available(void)
{
#ifdef WP_TF_COMBAT_TEST
 return (g_tf_guard_proof&3u)==3u;
#else
 return 0;
#endif
}
static struct tf_state *owned(uint8_t *p)
{
#ifndef WP_TF_COMBAT_TEST
 (void)p;return 0;
#else
 /* W29 (MP2): remote hunters never run local guard admission, costs, chip, or counters. */
 if(!MS_IS_LOCAL(p))return 0;
 struct tf_state *s=wp_tf_find(p);
 if(!tf_guard_available()||!(FIELD(uint8_t,p,0x2749)&1u)||!s||wp_hunter_kind(p)!=WP_TONFA||s->owner!=p||!s->enabled||!s->drawn||(s->group!=1u&&s->group!=2u)||
    FIELD(uint16_t,p,0x2506)!=0x10u||FIELD(uint16_t,p,0x250a)!=(s->group==2u?18u:s->action))return 0;
 if(s->group==2u)return tf_guard_available()&&tf_guard_controller_action(s->action)?s:0;
 if(s->gp && (g_tf_guard_proof&TF_GUARD_GP))return s;
 return 0;
#endif
}
int tf_guard_state(uint8_t *p)
{
 struct tf_state *s=owned(p);if(!s)return 0;
 /* Native2f2ba0 already applies hard100, GuardUp20 and angle-bypass40.
  * No remaining GU flag is a Frontier microhit or chip-through carrier. */
 return 1;
}
int tf_guard_stamina_c(uint32_t *r,void *native_sp)
{
 (void)native_sp;uint8_t *p=(uint8_t *)(uintptr_t)r[4];
 struct tf_state *s=owned(p);
 /* Source109148c0 ->10a8c390 Tonfa jump-table entry returns constant1;
  * 109bede0 returns2 for group1. Neither regular Guard nor GP has GU's150
  * minimum. Skip ONLY that foreign threshold for authenticated owned guards;
  * preserve earlier hard-unblockable/GuardUp and later angle/state gates. */
 if(!s)return 0;
 count(&g_tf_guard.stamina_bypass);return 1; /* ->2f2d68 */
}
int tf_guard_angle_c(uint32_t *r,void *native_sp)
{
 (void)native_sp;uint8_t *p=(uint8_t *)(uintptr_t)r[4];
 if(!owned(p))return 0;
 unsigned yes=tf_guard_angle(FIELD(uint16_t,p,0x14a0),(uint16_t)r[8]);
 if(yes){count(&g_tf_guard.angle_accept);return 1;} /* ->2f2e7c */
 r[6]=0;count(&g_tf_guard.angle_reject);return 2; /* ->2f2cc8 */
}
int tf_guard_apply_typed(uint8_t *p,const TfGuardInput *in,int32_t *damage)
{
 struct tf_state *s=owned(p);
 if(!s||!in||!damage||*damage<0||in->damage!=(unsigned)*damage||
    in->damage>0x1fffffffu||in->gp!=!!s->gp||in->micro||in->chip_through||in->guard_delta)return 0;
 const TfSkills base={0};TfGuardResult out=tf_guard_response(in,&base);
 if(in->gp){
  /* Ordinary GP: no recoil, HP/chip, stamina, sharpness, action switch, or
   * tf_interrupt. Source clock, active hit slots & cancel state all survive. */
  count(&g_tf_guard.gp);
 }else{
  /* Native Constitution/food/bubble/juice/locality ONCE; source->GU units2x.
   * Do not call GS2a609c (150/200/360 bases) or pre-apply Constitution. */
  MS_STAMINA(p,-2.0f*out.stamina,0);
  FN(void (*)(void *,int,int),0x2ad288)(p,-(int)out.sharpness,0);
  count(&g_tf_guard.regular);
 }
 int faint=0;
 if(out.chip){
  /* Explicit source ordinary chip (quarter; decision59, capped50).
   * Native class5 blade helper divides by4: inverse input delivers EXACTLY
   * out.chip via its normal HP/red-health/faint path. Private flags word0,
   * never a write to incoming attack flags or a GU20==Frontier80 assumption. */
  uint32_t flags=0;int32_t request=(int32_t)(4u*out.chip);
  faint=FN(int (*)(void *,void *,int32_t *,unsigned),0x2f4cc8)
    (p,&flags,&request,(uint16_t)(FIELD(uint16_t,p,0xfec)+0x4000-FIELD(uint16_t,p,0x3218)));
  *damage=request;
 }else *damage=0;
 if(faint){count(&g_tf_guard.faints);tf_interrupt(s);}
 if(!in->gp && !faint){
   /* Source2/11 or2/10, W4 motions1450/1451. Native tag18 dispatches
    * our own controller; no native GU recoil action is called. */
   /* Costs already committed: an aborted queue must never fall through and
    * let GU apply them again. Keep the accepted native epilogue. */
   if(!tf_guard_recoil(s,out.recoil))tf_physics_safe_abort(s);
 }
 return 1;
}
int tf_guard_response_c(uint32_t *r,void *native_sp)
{
 (void)native_sp;uint8_t *p=(uint8_t *)(uintptr_t)r[4];
 struct tf_state *s=owned(p);
#ifdef WP_TF_COMBAT_TEST
 /* GU raw guard bit may reach this seam without slot357. Do not delegate a
  * stale/inactive local Tonfa to the GS stand-in response. Native hit stays pending. */
 if(!s&&tf_guard_available()&&MS_IS_LOCAL(p)&&wp_hunter_kind(p)==WP_TONFA){
  count(&g_tf_guard.unsupported);r[7]=0;return 1;
 }
#endif
 if(!s||!r[6])return 0;
 int32_t *damage=(int32_t *)(uintptr_t)r[5];if(!damage||*damage<0)return 0;
 unsigned power=FN(unsigned (*)(void *),0x2f4a2c)(p);
 /* Source Guard-1 adds5 (109153a0), GU Guard Down adds10. Keep source
  * numbers unless a user override exists. Positive tiers/composites retain
  * native priority and the proven -10/-20 adjustments. */
 unsigned raw=FIELD(uint8_t,p,0x3217);
 if(power>raw&&FN(int (*)(void *,unsigned),0x2864c4)(p,0xaa))power=raw+5;
 /* Decisions59/60: all admitted GU hits use the ordinary source profile. */
 TfGuardInput in={!!s->gp,power,0,0,(unsigned)*damage,0};
 if(!tf_guard_apply_typed(p,&in,damage))return 0;
 *(uint8_t *)(uintptr_t)r[6]=0;
 /* Native secondary guarded-hit effects, retained ahead of accepted epilogue.
  * Effect semantics beyond ordinary synthetic hits still need observation. */
 if(!FN(int (*)(void *,unsigned),0x2864c4)(p,0xab)&&
    !FN(int (*)(void *,unsigned),0x2864c4)(p,0x13d)&&
    FN(int (*)(void *,unsigned),0x2864e0)(p,0x12)!=1)
  FN(void (*)(void *),0x2f2fa0)(p);
 r[7]=1; /* ->2f0770 native stack epilogue, never bx LR from this midpoint. */
 return 1;
}
#endif
