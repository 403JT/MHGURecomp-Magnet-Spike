#include "tf_guard.h"
unsigned tf_guard_angle(uint16_t facing,uint16_t incoming)
{int d=(int16_t)(facing-incoming);return d>=-20025&&d<=20025;}
TfGuardResult tf_guard_response(const TfGuardInput *v,const TfSkills *s)
{return tf_guard_response_profile(v,s,2);}
TfGuardResult tf_guard_response_profile(const TfGuardInput *v,const TfSkills *s,unsigned profile)
{
 unsigned enhanced=profile&1,cap_small=enhanced?13:19,cap_large=enhanced?25:50;
 TfGuardResult r={0};if(v->gp){r.chip=v->chip_through?v->damage/2:0;if(r.chip>cap_small)r.chip=cap_small;return r;}
 int power=(int)v->power+v->guard_delta;if(power<1)power=1;if(power>255)power=255;
 r.recoil=power<15?1:2;r.sharpness=power<15?2:6;
 unsigned tier=v->micro?0:power<15?1:power<40?2:3;
 static const unsigned costs[3][4]={{10,50,75,180},{10,25,50,180},{10,50,100,360}};
 r.stamina=costs[enhanced?((profile&2)?1:2):0][tier]*tf_skill_stamina(s);
 r.chip=v->chip_through?v->damage/2:power>=15?v->damage/4:0;
 /*10917497..cd: source2/10 uses the large cap, all other guards small. */
 unsigned cap=power>=15?cap_large:cap_small;if(r.chip>cap)r.chip=cap;
 return r;
}
