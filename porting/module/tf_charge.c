#include "tf_charge.h"
#include "tf_charge_data.inc"
unsigned tf_kenbu_action(unsigned a){return a==57||a==58||a==137||a==138||(a>=118&&a<=126);}
void tf_charge_clear_kenbu(TfCharge *c)
{
 c->active=c->swing=c->boom=0;c->hits[0]=c->hits[1]=0;
 c->first_target=0;c->boomed[0]=c->boomed[1]=0;
}
void tf_charge_enter(TfCharge *c,unsigned previous,unsigned a)
{
 c->phase=c->wait=c->entry=c->boom=0;
 if(!(a==87&&(previous==91||previous==92||previous==93||previous==140)))c->paid=0;
 if(!tf_kenbu_action(a))tf_charge_clear_kenbu(c);
}
unsigned tf_kenbu_bucket(TfCharge *c,uint32_t mon_id)
{
 /* C: 0x11333fe0 records first large monster in bucket 0, any other large monster in bucket 1. */
 if(!c||!c->active||!mon_id)return 2u;
 if(!c->first_target){c->first_target=mon_id;return 0u;}
 return c->first_target==mon_id?0u:1u;
}
void tf_kenbu_contact(TfCharge *c,unsigned target)
{if(c->active&&target<2&&c->hits[target]<32767)c->hits[target]++;}
unsigned tf_kenbu_kaihou_contact(TfCharge *c,unsigned bucket)
{
 /* C: 0x11203f60 + 0x113367c0 + mhfdat+0x958: tier tags 50/100/200 (1..3 / 4..11 / 12+ hits); once/bucket.
  * Delivery HP scales by weapon attack via tf_kenbu_kaihou_hp (D99: 10%/20%/38%). */
 if(!c||!c->active||bucket>=2||c->boomed[bucket]||!c->hits[bucket])return 0;
 c->boomed[bucket]=1;
 unsigned h=c->hits[bucket];return h>=12?200:h>=4?100:50;
}
unsigned tf_kenbu_kaihou_hp(unsigned tier_tag,unsigned weapon_raw)
{
 if(!tier_tag||!weapon_raw)return 0;
 unsigned pct=tier_tag>=200u?38u:tier_tag>=100u?20u:10u;
 unsigned hp=(weapon_raw*pct+50u)/100u;
 return hp?hp:1u;
}
int tf_kenbu_swing_mv(unsigned swing,unsigned ex_buff)
{
 /* C: 0x11205870 (mhfdat+0x95c, 25 entries) then 0x11334460 (EX buff 1.05x). */
 unsigned idx=swing?swing-1:0;
 int mv=idx<4?12:idx<8?14:idx<12?16:23;
 return tf_ex_buff_value(mv,ex_buff);
}
unsigned tf_kenbu_boom(const TfCharge *c)
{unsigned h=c->hits[0]>c->hits[1]?c->hits[0]:c->hits[1];return h>=12?200:h>=4?100:h>=1?50:0;}
unsigned tf_kenbu_aura(const TfCharge *c){return c->swing>12?3:c->swing>8?2:c->swing>4?1:0;}
static unsigned crossing(const TfChargeSample *s,float frame)
{
 if(s->blending||!s->active)return 0;
 float next=s->frame+s->advance;
 if(next>s->end){if(!s->looping)next=s->end;else next=next-s->end+s->loop_start;}
 /* C: literal11341ea0 interval. One spend per call, even at high speed. */
 return frame>=s->frame&&frame<next;
}
unsigned tf_charge_update(TfCharge *c,TfGauges *g,const TfChargeSample *s,float speed)
{
 c->speed=speed;unsigned a=s->action;if(s->group!=1)return 0;
 if(a==46||a==59||a==87||a==94){
  unsigned motion=a==87?1403:a==94?1409:1416;
  float one=a==87?0:a==94?40:14,two=a==87?30:a==94?100:94,three=a==87?64:a==94?60:154;
  if(s->active&&!s->blending){
   if(!c->phase&&s->motion==motion&&s->frame>=one)c->phase=1;
   if(c->phase==1&&s->frame>=two)c->phase=2;
   if(c->phase==2&&s->frame>=three&&s->loop>=(a==94?1u:0u))c->phase=3;
  }
 }
 if((a==87||a==94||a==91||a==92||a==93||a==140)&&s->ex_armed&&!c->paid){tf_gauge_spend(g,500);c->paid=1;}
 if(a==57||a==137||a==138){
  g->fill_enabled=0;
  if(!c->entry){tf_charge_clear_kenbu(c);c->active=1;tf_gauge_spend(g,80);c->entry=1;}
  if((g->ex<=0&&!g->kyomei)||s->control_state==2)return 58;
 }else if(a>=118&&a<=126){
  g->fill_enabled=0;c->active=1;
  for(unsigned i=0;i<12;i++)if(crossing(s,checkpoints[i])){tf_gauge_spend(g,80);break;}
  if((g->ex<=0&&!g->kyomei)||s->control_state==2)return 58;
 }else if(a==58){
  g->fill_enabled=0;
  if(!c->phase){if(++c->wait>10)c->phase=1;}
  else if(c->phase==1&&s->active&&!s->blending&&s->frame>=TF_KAIHOU_FRAME){tf_charge_clear_kenbu(c);c->phase=2;}
 }
 return 0;
}
