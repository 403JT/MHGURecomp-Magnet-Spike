/* Native cUIOWeaponChargeAxe adapter. GU owns all resource references/lifetime. */
#ifdef WP_TF_ENGINE
#include "ms.h"
#include "tf_engine.h"
#include "tf_hud.h"
#include "tf_hud_data.inc"
#define WIDGET_VT 0x1777e5c
#define TEXTURE_VT 0x178fcc8
typedef void (*show_t)(void *,unsigned,int);
typedef void (*visible_t)(void *,int);
typedef void (*scalar_t)(void *,float);
typedef void (*vec_t)(void *,const float *);
typedef void (*colour_t)(void *,const uint32_t *);
typedef void (*res_t)(void *);
typedef void (*setres_t)(void *,void *);
#define SHOW FN(show_t,0x54533c)
#define VISIBLE FN(visible_t,0xa47950)
static TfHudClock clock;
struct tf_hud_diagnostics { uint32_t missing,malformed,rebinds; } g_tf_hud_diagnostics;
static uint8_t *local(void)
{void **at=*(void ***)MAIN(0x1838d80);return at&&*at?FN(uint8_t *(*)(void *),0x276278)(*at):0;}
static unsigned kind(uint8_t *p){return p?wp_hunter_kind(p):WP_NONE;}
static uint8_t *element(uint8_t *g,unsigned n)
{
 if(!g||n>=6||FIELD(uint32_t,g,0x298)<6)return 0;
 uint8_t **list=FIELD(uint8_t **,g,0xf8);return list?list[n]:0;
}
static int owned(uint8_t *r){return r&&ms_path_has(r,"tf_hud");}
static int bind(uint8_t *w,const char *path)
{
 uint8_t *r=ms_resource(0x212619c,path);
 if(!r||!FIELD(void *,r,0x64)){if(r)FN(res_t,0x887660)(r);g_tf_hud_diagnostics.missing++;return 0;}
 ((setres_t)(uintptr_t)MS_VT(w,0x2c))(w,r);FN(res_t,0x887660)(r);return 1;
}
int tf_hud_load_c(uint32_t *r)
{
 uint8_t *w=(uint8_t *)(uintptr_t)r[R0];if(!w||FIELD(uint32_t,w,0)!=MAIN(WIDGET_VT)||kind(local())!=WP_TONFA)return 0;
 if(!bind(w,"mhgu_de\\tf_hud"))return 0;r[R0]=0;return 1;
}
static struct { uint8_t *w,*res,*p;unsigned kind; } attempted;
static int rebind(uint8_t *w,uint8_t *p,unsigned k)
{
 uint8_t *res=FIELD(uint8_t *,w,4);
 if(attempted.w==w&&attempted.res==res&&attempted.p==p&&attempted.kind==k)return 0;
 attempted.w=w;attempted.res=res;attempted.p=p;attempted.kind=k;g_tf_hud_diagnostics.rebinds++;
 if(k==WP_TONFA)return bind(w,"mhgu_de\\tf_hud");
 if(k==WP_MS)return bind(w,"mhgu_de\\ms_hud");
 /* Its own vt+28 selects the correct language's native donor ID. */
 ((res_t)(uintptr_t)MS_VT(w,0x28))(w);return 1;
}
void tf_hud_after(struct tf_state *s,float dt)
{
 if(!s||!s->owner||!MS_IS_LOCAL(s->owner))return;
 unsigned hits=s->charge.hits[0]>s->charge.hits[1]?s->charge.hits[0]:s->charge.hits[1];
 tf_hud_clock(&clock,s->owner,1,s->charge.active&&hits>=12,dt);
}
int tf_hud_c(uint32_t *regs)
{
 uint8_t *w=(uint8_t *)(uintptr_t)regs[R0];if(!w||FIELD(uint32_t,w,0)!=MAIN(WIDGET_VT))return 0;
 uint8_t *p=local(),*res=FIELD(uint8_t *,w,4),*gui=FIELD(uint8_t *,w,0x24);unsigned k=kind(p);
 int ours=owned(res),ms=res&&ms_path_has(res,"ms_hud");
 if(k!=WP_TONFA&&!ours&&!(ms&&k!=WP_MS))return 0;
 if(gui)for(unsigned i=0;i<6;i++)if(i!=3)SHOW(gui,i,0);
 if(k!=WP_TONFA){
  tf_hud_clock(&clock,0,0,0,0);
  if(p&&rebind(w,p,k))return 1;
  return 1;
 }
 if(!ours){if(!rebind(w,p,k))return 1;gui=FIELD(uint8_t *,w,0x24);res=FIELD(uint8_t *,w,4);if(!owned(res))return 1;}
 uint8_t *root=element(gui,3),*e=element(gui,5);
 uint8_t **tree=e?FIELD(uint8_t **,e,0xd8):0;
 uint8_t *player=e?FIELD(uint8_t *,e,0xdc):0,*rec=player?FIELD(uint8_t *,player,0x9c):0;
 if(!root||!tree||!rec||FIELD(uint16_t,rec,4)!=TF_HUD_FIRST_SUB+TF_HUD_LAYERS){g_tf_hud_diagnostics.malformed++;return 1;}
 uint8_t **layers=tree+TF_HUD_FIRST_SUB;
 for(unsigned i=0;i<TF_HUD_LAYERS;i++)if(!layers[i]||FIELD(uint32_t,layers[i],0)!=MAIN(TEXTURE_VT)){g_tf_hud_diagnostics.malformed++;return 1;}
 int shown=(FIELD(uint32_t,root,0x54)&3)==3;
 struct tf_state *s=wp_tf_find(p);TfHudView view={0};TfHudPlan plan;
 if(shown&&s&&s->owner==p){
  const TfGauges *g=tf_gauge_view(s);unsigned hits=s->charge.hits[0]>s->charge.hits[1]?s->charge.hits[0]:s->charge.hits[1];
  /* D114: Frontier 11344b50/11326df0 draws EX (Dodge) on the top blue row and
   * Combo on the bottom red/yellow row. TfHudView.combo feeds the top row and
   * TfHudView.ex feeds the bottom row (legacy W11a field names kept intact). */
  view=(TfHudView){g->ex_display,g->combo_display,g->combo_timer,g->combo_max,g->kyomei,g->kyomei_max,g->pulse,clock.owner==p?clock.phase:0,1,g->mode,s->charge.active,hits>255?255:hits};
 }else if(!s||s->owner!=p)tf_hud_clock(&clock,0,0,0,0);
 tf_hud_plan(&view,&plan);SHOW(gui,5,shown&&view.valid);
 static const uint32_t corners[]={0xa4dd10,0xa4dd54,0xa4dd98,0xa4dddc};
 for(unsigned i=0;i<TF_HUD_LAYERS;i++){
  TfHudLayer *l=plan.layer+i;uint8_t *inst=layers[i];
  if(!l->visible){VISIBLE(inst,0);continue;}
  FN(scalar_t,0xa4ab2c)(inst,l->x);FN(scalar_t,0xa4ab58)(inst,l->y);
  float size[]={l->w,l->h},uv[]={l->u0,l->v0,l->u1,l->v1};
  ((vec_t)(uintptr_t)MS_VT(inst,0x70))(inst,size);FN(vec_t,0xa4fb58)(inst,uv);
  for(unsigned j=0;j<4;j++)FN(colour_t,corners[j])(inst,&l->colour);VISIBLE(inst,1);
 }
 return 1;
}
#endif
