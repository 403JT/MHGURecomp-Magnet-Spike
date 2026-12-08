/* C: 11325d70 /11326240 /11326df0 /11326560, final ZZ Extreme, 5 bars.
 * S: explicit input samples; no native contact/quest/roster inference. */
#include "tf_gauges.h"
#include "tf_gauge_data.inc"
static int cap(int n){return n<0?0:n>2500?2500:n;}
void tf_gauge_reset(TfGauges *g,uint32_t quest)
{for(unsigned i=0;i<sizeof *g;i++)((uint8_t *)g)[i]=0;g->quest=quest;g->fill_enabled=1;}
unsigned tf_gauge_bars(const TfGauges *g){return cap(g->combo)/500;}
void tf_gauge_sync(TfGauges *g){g->packed=3*tf_gauge_bars(g)+g->mode;}
int tf_gauge_fill(TfGauges *g,int fill,unsigned evade,int focus)
{
 if(fill<0||fill>32767||evade>1)return 0;
 unsigned bars=tf_gauge_bars(g);
 g->combo_timer=g->combo_max=((210*bars+(5-bars)*300)/5)<<12;
 /* Preserve MULSS normalization BEFORE input multiplication. */
 float scale=1000.0f*0.001f;
 int combo=(int)(scale*(float)fill);g->combo=cap(g->combo+combo);
 if(!g->fill_enabled&&!g->kyomei)return 0;
 scale=(float)tf_ex_fill[tf_gauge_bars(g)][evade]*0.001f;
 int ex=(int)(scale*(float)fill);
 /* Decision34 adds the approved negative GU mapping. */
 if(focus>0)ex=(int)((float)ex*1.2f);else if(focus<0)ex=(int)((float)ex*0.8f);
 g->ex=cap(g->ex+ex);return ex;
}
int tf_gauge_hit_fill(unsigned n,unsigned hz,unsigned sum,unsigned bonus,unsigned mode)
{
 if(!n||!sum||n>256||hz>255||sum>65280)return 0;
 unsigned r=(n*hz*100)/sum;
 unsigned fill=bonus?(2*r+24)/25:(2*r+4)/5;
 return mode==0?(fill*1200)/1000:fill;
}
int tf_gauge_evade_fill(unsigned power){return power<=32767?(int)((float)power*7.5f):0;}
unsigned tf_gauge_decay(const TfGaugeSample *s)
{
 unsigned rate=4096;unsigned a=s->action;
 if(s->group==0){if((a>=107&&a<=110)||(a>=126&&a<=129)||a==200||a==241)rate=1024;}
 else if(s->group==1){switch(a){
 case 6:case 7:case 35:case 39:case 46:case 59:case 63:case 67:case 75:case 76:case 77:case 78:case 79:case 80:case 81:case 84:case 85:case 136:rate=1024;break;
 default:if(a>=100&&a<=113)rate=1024;}}
 else if(s->group==2){switch(a){case 1:case 3:case 10:case 11:case 12:case 23:case 60:rate=1024;}}
 if(s->drawn&&s->air){
  unsigned m=0;
  if(s->group==1){if(a==11||a==23)m=1022;else if(a==12)m=1023;
   else if(a>=40&&a<=43)m=1024+a-40;else if(a>=114&&a<=117)m=1024+a-114;}
  if(m&&m==s->motion)rate>>=2;else rate/=2;
 }
 if(s->focus>0)rate=rate*700/1000;return rate;
}
void tf_gauge_wipe(TfGauges *g){g->ex=g->combo=g->combo_timer=g->combo_max=0;g->buff=0;}
static int ease(int old,int value,int divisor)
{if(old<value)return old+(divisor-1+value-old)/divisor;if(old>value)return old+(value-old-divisor+1)/divisor;return old;}
static void tick(TfGauges *g,const TfGaugeSample *s)
{
 if(!s->drawn)g->buff=0;else if(g->buff)g->buff--;
 if(s->group==3||(s->group==2&&s->action==161))tf_gauge_wipe(g);
 g->fill_enabled=!(s->group==1&&(s->action==57||s->action==58||(s->action>=118&&s->action<=126)||s->action==137||s->action==138));
 if(g->kyomei)tf_gauge_fill(g,2500,0,s->focus);
 unsigned rate=g->kyomei?0:tf_gauge_decay(s);
 /* Source zeroes timer on crossing; wipes gauge on next source tick. */
 if(g->combo_timer<=0)g->combo=0;
 else g->combo_timer=g->combo_timer>(int)rate?g->combo_timer-rate:0;
 unsigned d=g->kyomei?1:8;
 g->combo_display=ease(g->combo_display,g->combo,d);g->ex_display=ease(g->ex_display,g->ex,d);
 g->pulse=(g->pulse+1)%60;
 if(g->pause&&!(s->group==1&&(s->action==5||s->action==9||s->action==13||s->action==62||s->action==66||s->action==86)))g->pause=0;
 if(g->kyomei&&!g->pause)g->kyomei--;
 if(!g->kyomei)g->kyomei_max=0;
}
void tf_gauge_tick(TfGauges *g,float dt,const TfGaugeSample *s)
{if(!(dt>=0&&dt<=60))return;
 if(!s->drawn)g->buff=0;
 if(s->group==3||(s->group==2&&s->action==161))tf_gauge_wipe(g);
 g->remainder+=dt;while(g->remainder>=1){g->remainder-=1;tick(g,s);}}
int tf_gauge_spend(TfGauges *g,unsigned points)
{if(points>32767)return 0;if(!g->kyomei)g->ex=points>=(unsigned)g->ex?0:g->ex-points;return 1;}
void tf_gauge_kyomei(TfGauges *g,unsigned parts)
{if(!parts)return;unsigned n=g->kyomei+(parts==1?300:parts==2?600:1200);g->kyomei=n>65535?65535:n;
 if(g->kyomei>g->kyomei_max)g->kyomei_max=g->kyomei;g->pause=1;}
void tf_gauge_buff(TfGauges *g){g->buff=450;}
void tf_gauge_mode(TfGauges *g,unsigned mode){if(mode<3){g->mode=mode;tf_gauge_sync(g);}}
void tf_gauge_pile(TfGauges *g,unsigned side,unsigned state)
{if(side>1||state>=5)return;unsigned v=state==0?0:state==3?5:6;
 if(state==1)v=tf_pile_left[g->mode];else if(state==2)v=tf_pile_right[g->mode];
 if(side)g->right=v;else g->left=v;}
float tf_gauge_reach(unsigned set,unsigned mode)
{if(mode>2)return 0;if(set>=1&&set<=4)return mode==0?-43.0f:mode==1?-83.0f:-143.0f;
 if(set==8)return mode==0?33.0f:mode==1?3.0f:-23.0f;return 0;}
int tf_combo_raw(int raw,unsigned bars)
{if(bars>5)bars=5;if(!bars)return raw;float scale=(float)(100+10*bars)*0.01f;return (int)((float)raw*scale);}
int tf_ex_buff_value(int base,unsigned active)
{if(!active)return base;float scale=(float)(1000+50)*0.001f;return (int)((float)base*scale);}
