#include "tf_air.h"
#define G (-1.0909091234207153f)
#define HOVER (-0.7272727489471436f)
#define FLOAT (-0.3636363744735718f)
#define HEAVY (-4.3636364936828613f)
static float min(float a,float b){return a<b?a:b;}
void tf_air_reset(TfAir *p){*p=(TfAir){0};p->action=0xffff;p->bounces=3;p->switches=1;}
void tf_air_ground(TfAir *p,const float xyz[3])
{for(unsigned i=0;i<3;i++)p->anchor[i]=xyz[i];p->ceiling=xyz[1]+500;p->ceiling_v=0;p->pull_down=0;p->anchored=1;p->bounces=3;p->switches=1;}
void tf_air_integrate(float out[3],float v[3],const float a[3],float dt)
{
 float step=dt*0.5f;
 for(unsigned i=0;i<3;i++){out[i]=(v[i]+0.5f*(1+step)*a[i])*step;v[i]+=a[i]*step;}
}
unsigned tf_air_action(unsigned a)
{return a==9||a==11||a==12||a==23||a==25||a==26||a==34||(a>=40&&a<=43)||(a>=52&&a<=56)||(a>=114&&a<=117)||(a>=143&&a<=152);}
void tf_air_arm(TfAir *p){p->armed=1;}
void tf_air_ceiling(TfAir *p,float xyz[3],float floor,unsigned grounded)
{
 if(grounded){tf_air_ground(p,xyz);return;}
 if(!p->anchored)return; /* Native adapter must supply the takeoff anchor. */
 float x=xyz[0]-p->anchor[0],z=xyz[2]-p->anchor[2];
 if(xyz[1]-800>floor&&x*x+z*z>700*700)p->pull_down=1;
 if(p->pull_down){p->ceiling_v-=0.7272727489471436f;
  if(p->ceiling_v < -65.45454406738281f)p->ceiling_v=-65.45454406738281f;
  p->ceiling+=p->ceiling_v;if(p->ceiling<floor)p->ceiling=floor;
 }
 if(xyz[1]>p->ceiling)xyz[1]=p->ceiling;
}
void tf_air_update(TfAir *p,const TfAirSample *s,TfAirResult *r)
{
 *r=(TfAirResult){0};unsigned a=s->action;if(!tf_air_action(a))return;
 unsigned first=p->action!=a||!p->phase;
 if(first){p->action=a;p->phase=0;p->subphase=0;p->armed=0;p->v[0]=p->v[2]=p->a[0]=p->a[2]=0;}
 unsigned active=s->loaded&&!s->blending;
 if(a>=52&&a<=54){
  if(first&&p->bounces){p->v[1]=0;p->a[1]=HOVER;p->bounces--;}
  if(s->contact&&p->armed){p->armed=0;if(s->bounceable){p->a[1]=G;p->v[1]=-(4+(s->airborne_skill?4:0))*G;}}
  if(p->a[1]>G&&active&&s->frame>=(a==52?36:a==53?40:46))p->a[1]=G;
 }else if((a>=40&&a<=43)||(a>=114&&a<=117)||(a>=145&&a<=152)){
  if(first){p->v[1]=a>=149?0:p->v[1]*0.5f;p->a[1]=FLOAT;p->bounces=3;p->switches=1;}
  if(a>=145&&a<=148){if(p->a[1]>HEAVY&&s->loaded&&s->looping&&s->frame>=s->loop_start)p->a[1]=HEAVY;}
  else if(a>=149){
   if(s->contact&&p->armed){p->armed=0;if(s->bounceable){p->a[1]=G;p->v[1]=-(8+(s->airborne_skill?2:0))*G;}}
   /* C: DAT118e4670=28, not the oracle's30. Loaded channel gate is source+334. */
   if(p->a[1]>G&&s->loaded&&(s->motion==1445||(active&&s->frame>=28)))p->a[1]=G;
  }else if(p->a[1]>G&&s->loaded&&s->motion==1445)p->a[1]=G;
 }else if(a==143||a==144){
  if(first&&p->switches){p->v[1]=0;p->a[1]=-0.6181818246841431f;p->switches--;}
  if(p->a[1]>G&&s->loaded&&s->motion==1445)p->a[1]=G;
 }else if(a==11||a==12){
  if(first){p->v[1]=0;p->v[2]=a==11?7.5f:-5;p->a[1]=G;p->phase=1;return;}
  if(p->phase<2){if(!active||s->frame<52)return;p->phase=2;}
 }else if(a==23){
  if(first){p->v[1]=0;p->v[2]=10;p->phase=1;return;}
  if(p->phase==1){if(!active||s->frame<52){r->delta[2]=10;return;}p->v[2]=17.5f;p->a[1]=G;p->phase=2;}
 }else if(a==55){
  if(first){p->v[1]=40;p->v[2]=7;p->a[1]=-10;}
  if(!p->subphase&&p->v[1]<=0){p->a[1]=HEAVY;p->subphase=1;}
  else if(p->subphase==1&&p->v[1]<=-261.81817626953125f){p->a[1]=0;p->subphase=2;}
 }else if(a==56){
  if(first){p->v[1]=20;p->v[2]=15;p->a[1]=-2.5f;}
  if(s->contact&&s->bounceable){r->target=34;return;}
  if(!p->subphase&&p->v[1]<=0){p->a[1]=-2.1818182468414307f;p->subphase=1;}
  else if(p->subphase==1&&p->v[1]<=-130.90908813476562f){p->a[1]=0;p->subphase=2;}
 }else if(a==34){
  if(first){if(!active||s->frame<20)return;
   if(s->bounceable){p->a[1]=G;p->v[1]=-(8+(s->airborne_skill?4:0))*G;}}
 }else if(a==9){
  if(first){p->v[1]=0;p->a[1]=HOVER;}
  if(s->contact&&p->armed){p->armed=0;r->ryuki_contact=1;}
  if(active&&s->frame>=26)p->a[1]=-2.909090995788574f;
 }else if(a==25){if(first)p->a[1]=min(p->a[1],G);}
 else if(a==26&&first){p->v[1]=6.545454978942871f;p->a[1]=G;}
 if(!p->phase)p->phase=1;
 tf_air_integrate(r->delta,p->v,p->a,2);
 if(s->landing_allowed&&p->v[1]<0&&(s->grounded||s->position[1]+r->delta[1]<=s->floor)){
  if(a==9&&!active)return;
  if((a==11||a==12||a==23)&&s->wall_takeoff){r->wall=1;return;}
  r->delta[1]=s->floor-s->position[1];
  /* Source32/38 are attack-specific followups, not GU hard-landing actions. */
  r->target=a==55?32:a==56?38:a==9&&s->frame>=22?13:37;
  p->bounces=3;p->switches=1;
 }
}
