/* Literal source producers: 10a8dc90, 11328b20, 11328d00.
 * Inputs use Frontier's unsigned 16-bit relative-angle convention. */
#include "tf_engine.h"
int tf_ground_class(uint16_t a)
{
 if((uint32_t)a-0x6000u<=0x4000u)return 2;
 if((uint32_t)a-0x2000u<=0x4000u)return 1;
 return (uint32_t)a-0xa000u<=0x4000u?3:0;
}
int tf_second_side(uint16_t raw,unsigned stick,unsigned left)
{
 int a=(int16_t)raw,b=!!left;
 if(!stick)return b?6:7;
 if(a<=0){
  if(a<-0x4000){
   if(a>-0x705c&&a<-0x4fa4)return b?111:105;
   if(a>-0x6001)return b?6:105;
   return b?110:104;
  }
  if(a>-0x305c&&a<-0xfa4)return b?106:100;
  if(a<-0x2000)return b?6:106;
 }else{
  if(a>0x4000){
   if(a>0x4fa4&&a<0x705c)return b?109:103;
   if(a<0x6001)return b?109:7;
   return b?110:104;
  }
  if(a>0xfa4&&a<0x305c)return b?108:102;
  if(a>0x2000)return b?108:7;
 }
 return b?107:101;
}
void tf_direction_source(struct tf_state *s,uint16_t a,unsigned stick)
{
 s->direction.angle=a;s->direction.stick=!!stick;
 s->direction.source_valid=1;
 s->direction.ground_class=tf_ground_class(a);
 /* Left/right side is selected at the dispatch call, not latched from the
  * previous virtual tag. Keep the explicit precomputed override supported. */
 s->direction.second_side=-1;
}
int tf_direction_from_gu(struct tf_state *s,uint16_t a,uint16_t origin,int sign,unsigned stick)
{
 if(sign!=1&&sign!=-1)return 0;
 tf_direction_source(s,(uint16_t)(sign*(int16_t)(a-origin)),stick);return 1;
}
