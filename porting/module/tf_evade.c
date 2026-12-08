#include "tf_evade.h"
float tf_evade_iframes(unsigned base,unsigned scaled,const TfSkills *s)
{float v=(float)base+(scaled?(float)tf_skill_iframe_ticks(s):0);return v>0?2*v:0;}
float tf_evade_cost(const TfSkills *s){return 75*tf_skill_stamina(s);}
float tf_dash_cost(const TfSkills *s,unsigned grace){return grace?0.5f*tf_skill_dash(s):0;}
/* C: mhfdat[0x8c0][+0x58] (0xe569e0, 50 entries) & mhfo-hd.dll 0x11336bd0:
 * rec+0xe bit 0 selects the 22 EX-evade buff actions (group 1 only);
 * all 50 Tonfa evade actions in the table award evade gauge fill (power*7.5). */
unsigned tf_evade_ex_action(unsigned a)
{return a==6||a==7||a==77||a==80||a==84||a==85||(a>=100&&a<=111)||a==136||(a>=149&&a<=152);}
unsigned tf_evade_fill_action(unsigned group,unsigned a)
{
 if(group==0u)return (a>=107u&&a<=110u)||(a>=126u&&a<=129u);
 if(group!=1u)return 0u;
 return tf_evade_ex_action(a)||a==1u||a==11u||a==12u||a==23u||a==34u||
  (a>=40u&&a<=43u)||(a>=114u&&a<=117u)||(a>=145u&&a<=148u);
}
TfEvadeDrive tf_evade_drive(unsigned a,unsigned motion,float f,float speed,unsigned blend,unsigned enabled)
{
 TfEvadeDrive r={0};float dist=0,start=0,end=0;unsigned axis=0,helper=0;
 if(!enabled)return r;
 if(a==77||a==136||a==80){axis=1;dist=a==80?-300:300;start=15;end=50;}
 else if(a==84||a==85){dist=a==84?300:-300;start=15;end=75;}
 else if(a==6||a==7){dist=a==6?300:-300;start=10;end=70;}
 else if(a>=100&&a<=113){
  /* C:11340bb0; signed vectors below are source localX/Z. */
  static const int8_t dirs[14][2]={{1,1},{0,1},{-1,1},{-1,-1},{0,-1},{1,-1},{1,1},{0,1},{-1,1},{-1,-1},{0,-1},{1,-1},{1,0},{-1,0}};
  if(blend||f<0||f>=30)return r;
  float d=(dirs[a-100][0]&&dirs[a-100][1]?424.2640686035156f:300)/30;
  r.x=dirs[a-100][0]*d;r.z=dirs[a-100][1]*d;return r;
 }else if(a==11||a==12||a==23){
  if(motion!=1022&&motion!=1023)return r;
  axis=1;dist=motion==1022?180:-180;start=10;end=54;
 }else if((a>=40&&a<=43)||(a>=114&&a<=117)){
  unsigned i=a>=114?a-114:a-40;axis=i==0||i==3;dist=i<=1?180:-180;end=28;helper=1;
 }else if(a>=145&&a<=152){
  unsigned i=(a-145)%4;axis=i==0||i==3;dist=(i<=1?1:-1)*(a>=149?100:200);start=a>=149?0:10;end=a>=149?30:40;helper=2;
 }else return r;
 if(helper==1){if(!blend&&f>=end)return r;}else if(blend||f<start||f>=end)return r;
 float d=dist/(end-start);if(helper==2)d*=speed;
 if(axis)r.z=d;else r.x=d;return r;
}
