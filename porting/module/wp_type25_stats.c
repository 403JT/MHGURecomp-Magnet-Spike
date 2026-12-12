/* C2: final-type native stat consumers; native/MS/alias tail-original.
 * Schema queries never imply listable/equippable content. D74 neutral innates.
 * GPL-3.0-or-later. */
#include "ms.h"
#include "wp_type25_stats.h"
#ifdef WP_TF_CATALOG
#include "tf_catalog.h"
static int rows(const uint8_t *entry,const uint8_t **base,const uint8_t **level)
{
    if(!entry)return 0;
    unsigned packed=FIELD(uint16_t,entry,4);
    return tf_catalog_rows(FIELD(uint16_t,entry,6),(packed>>5)&31u,base,level);
}
static int scalar(uint32_t *r,unsigned field)
{
    const uint8_t *entry=(const uint8_t *)r[R0],*base=0,*level=0;
    if(!entry || (FIELD(uint16_t,entry,4)&31u)!=WP_TONFA_FINAL_TYPE)return 0;
    unsigned selector=r[R1];r[R0]=0;
    if(!rows(entry,&base,&level))return 1;
    switch(field){
    case 0:r[R0]=(int16_t)FIELD(uint16_t,level,12);break; /* native sxth */
    case 1:r[R0]=(int8_t)level[15];break;
    case 2:r[R0]=level[11];break;
    case 3:{
        unsigned slot=(selector==1u);
        int ev=(int16_t)FIELD(uint16_t,level,16+2*slot);
        r[R0]=ev>0?base[21+slot]:0; /* L2-LIVE2: zero-magnitude reports no element */
        break;
    }
    case 4:
        if(selector<2){
            unsigned et=base[21+selector];
            r[R0]=et?(int16_t)FIELD(uint16_t,level,16+2*selector):0;
        }
        break;
    case 5:r[R0]=(int16_t)level[14];break; /* D110: native 0xdbe74 sxth(ldrb level+0xe) */
    }
    return 1;
}
#else
static int scalar(uint32_t *r,unsigned field){(void)r;(void)field;return 0;}
#endif
int wp_L2_C2_RAW_c(uint32_t *r){return scalar(r,0);}
int wp_L2_C2_AFFINITY_c(uint32_t *r){return scalar(r,1);}
int wp_L2_C2_SHARPNESS_c(uint32_t *r){return scalar(r,2);}
int wp_L2_C2_ELEMENT_TYPES_c(uint32_t *r){return scalar(r,3);}
int wp_L2_C2_ELEMENT_VALUES_c(uint32_t *r){return scalar(r,4);}
int wp_UI1_WEAPON_DEFENSE_c(uint32_t *r){return scalar(r,5);}
int wp_L2_C2_COLOR_c(uint32_t *r)
{
#ifdef WP_TF_CATALOG
    uint32_t *out=(uint32_t *)r[R0];const uint8_t *entry=(const uint8_t *)r[R1],*base=0,*level=0;
    if(!entry || (FIELD(uint16_t,entry,4)&31u)!=WP_TONFA_FINAL_TYPE)return 0;
    if(!out)return 1;
    /* Native0xdb3ec..3fc resolves this read-only default through its GOT. */
    *out=FIELD(uint32_t,MAIN(0x177eedc),0);
    if(rows(entry,&base,&level)){
        typedef void (*color_t)(uint32_t *,const uint8_t *);
        FN(color_t,0x1270e0)(out,base); /* native RGB lookup/alpha semantics */
    }
    return 1;
#else
    (void)r;return 0;
#endif
}
