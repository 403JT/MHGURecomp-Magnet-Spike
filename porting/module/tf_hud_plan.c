#include "tf_hud.h"
#include "tf_hud_data.inc"
/* D54 whole arrangement, translation only. Clearance proof pins this origin. */
#define OX 110
#define OY 62
_Static_assert(TF_HUD_CAP==TF_HUD_LAYERS,"HUD layout count");
static int clamp(int v){return v<0?0:v>2500?2500:v;}
void tf_hud_clock(TfHudClock *c,const void *owner,uint32_t quest,unsigned tier3,float dt)
{
 if(!c)return;
 if(!owner||!quest||!tier3){*c=(TfHudClock){0};return;}
 if(c->owner!=owner||c->quest!=quest){*c=(TfHudClock){owner,quest,0,0};}
 if(!(dt>0)||dt>120)return;
 c->remainder+=dt*.5f;
 while(c->remainder>=1){c->remainder-=1;c->phase=(c->phase+2)%109;}
}
static void rect(TfHudPlan *p,unsigned id,float x,float y,float w,float h,float u,float v,float uw,float vh,uint32_t colour)
{
 if(id>=TF_HUD_CAP||!(w>0)||!(h>0))return;
 p->layer[id]=(TfHudLayer){x+OX-105,y+OY-36,w,h,u,v,u+uw,v+vh,colour,1};
}
static void sprite(TfHudPlan *p,unsigned id,unsigned n,int x,int y,int width)
{
 const struct tf_sprite_rect *s=tf_sprites+n;int w=width<0?s->w:width;
 if(w>s->w)w=s->w;
 rect(p,id,x,y,w,s->h,s->u,s->v,w,s->h,0xffffffffu);
}
void tf_hud_plan(const TfHudView *s,TfHudPlan *p)
{
 if(!p)return;
 for(unsigned i=0;i<sizeof *p;i++)((volatile uint8_t *)p)[i]=0;
 if(!s||!s->valid||(s->mode!=0&&s->mode!=2))return;
 int combo=clamp(s->combo),ex=clamp(s->ex),bars=combo/500;
 sprite(p,TF_L_MODE,s->mode==2?TF_S_MODE_LONG:TF_S_MODE_SHORT,105,50,-1);
 sprite(p,TF_L_SOCKET,TF_S_TIMER_SOCKET_BG,186,36,-1);
 if(s->timer>0&&s->timer_max>0){
  /* Source x87 computes timer*pi/max before the single float store. Avoid
   * rounding the ratio to float first: that can move an endpoint by a pixel. */
  union {float f;uint32_t u;} r;r.f=s->timer>=s->timer_max?3.1415927410125732f:(float)((double)s->timer*3.1415927410125732421875/(double)s->timer_max);
  unsigned i=0;while(i+1<sizeof tf_timer_states/sizeof *tf_timer_states&&tf_timer_states[i+1].angle_bits<=r.u)i++;
  unsigned n=tf_timer_states[i].mask;
  rect(p,TF_L_TIMER,188,36,44,44,n%10*48+2,n/10*48+2,44,44,0xffffffffu);
 }
 sprite(p,TF_L_RING,TF_S_TIMER_RING_OVERLAY,178,36,-1);
 for(int i=0;i<5;i++){
  sprite(p,TF_L_EX_FRAME0+i,i==4?TF_S_EX_FRAME_CAP:TF_S_EX_FRAME_SLOT,i==4?308:211+i*24,65,-1);
  if(ex>i*500)sprite(p,TF_L_EX_FILL0+i,ex>=(i+1)*500?TF_S_EX_FILL_FULL:TF_S_EX_FILL_PARTIAL,217+i*24,69,ex>=(i+1)*500?-1:(ex-i*500)*24/500);
 }
 sprite(p,TF_L_COMBO_LEFT,TF_S_COMBO_FRAME_LEFT,218,36,-1);
 for(int i=0;i<4;i++)sprite(p,TF_L_COMBO_MID0+i,TF_S_COMBO_FRAME_MID,249+i*28,36,-1);
 sprite(p,TF_L_COMBO_CAP,TF_S_COMBO_FRAME_CAP,361,37,-1);
 if(combo){const struct tf_sprite_rect *w=tf_sprites+TF_S_WHITE_4X4_SYNTHETIC;rect(p,TF_L_COMBO_PARTIAL,221,42,combo*28/500,10,w->u+1,w->v+1,1,1,0xff89dfecu);}
 for(int i=0;i<bars;i++){
  sprite(p,TF_L_COMBO_FULL0+i,TF_S_COMBO_FILL_FULL,221+i*28,41,-1);
  unsigned phase=s->pulse%60;
  if(phase<16){const struct tf_sprite_rect *f=tf_sprites+TF_S_COMBO_SHIMMER_STRIP;rect(p,TF_L_SHIMMER0+i,221+i*28,41,27,12,f->u+(15-phase)*57/15,f->v,27,12,0xffffffffu);}
 }
 if(s->kyomei&&s->kyomei_max){
  unsigned t=s->kyomei>s->kyomei_max?s->kyomei_max:s->kyomei;
  unsigned top=t*140/s->kyomei_max,bot=t*120/s->kyomei_max;
  for(int i=0;i<5;i++){
   int w=(int)top-i*28;if(w>0)sprite(p,TF_L_COMBO_GOLD0+i,TF_S_KYOMEI_TOP_GLOW,220+i*28,41,w>=28?-1:w+1);
   w=(int)bot-i*24;if(w>0)sprite(p,TF_L_EX_GOLD0+i,TF_S_KYOMEI_BOT_GLOW,215+i*24,68,w>=24?-1:w);
  }
 }
 if(s->kenbu){
  unsigned tier=s->hits>=12?3:s->hits>=4?2:s->hits>=1?1:0;
  sprite(p,TF_L_ORB,TF_S_KENBU_ORB_T0+tier,202,51,-1);
  if(tier==3){const struct tf_glow_frame *f=tf_glow_frames+s->glow%109;rect(p,TF_L_GLOW,f->x,f->y,f->w,f->h,f->u,f->v,f->w,f->h,0xffffffffu);}
 }
}
