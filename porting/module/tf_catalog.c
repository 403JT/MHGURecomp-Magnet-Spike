/* Private final-namespace schema. D/C2/E/F/G must close before exposure.
 * Linked only by --tonfa-catalog-offline; no production-ready data.
 * GPL-3.0-or-later. */
#include "ms.h"
#include "tf_catalog.h"
/* L2-F1M BEGIN: explicit family appearance and paired resource IDs. */
#include "tf_catalog_models.h"
/* L2-F1M END */
#include "tf_catalog_data.inc"
#include "tf_catalog_strings.inc"
#include "tf_catalog_recipes.inc"
/* L2-H BEGIN: explicit cohort data; schema-only builds retain full providers. */
#ifdef WP_TF_H_COHORT
#include "tf_catalog_cohorts.inc"
#else
#define TF_H_CREATE_COUNT TF_CATALOG_CREATE_COUNT
#define TF_H_PROCESS_COUNT TF_CATALOG_PROCESS_COUNT
#endif
/* L2-H END */
/* L2-G1 BEGIN: D75 approved derives, absent from the C1 seed schema. */
#include "tf_g1_branch_pairs.inc"
/* L2-G1 END */
#define BASE_SLOTS 90u
static uint32_t base_vt[2+BASE_SLOTS];
static uint32_t bases[TF_CATALOG_BASE_COUNT][10];
static uint32_t levels[TF_CATALOG_LEVEL_COUNT][6];
static uint32_t creates[TF_CATALOG_CREATE_COUNT][11];
static uint32_t processes[TF_CATALOG_PROCESS_COUNT][9];
static unsigned initialized;
#ifdef WP_TF_CATALOG_TEST
static uint8_t fixture_ready[TF_CATALOG_BASE_COUNT];
int tf_catalog_test_set(unsigned id,unsigned state)
{
    if(!id || id>=TF_CATALOG_BASE_COUNT || (state&~6u))return 0;
    fixture_ready[id]=(uint8_t)state;return 1;
}
#endif
static unsigned final_type(void){return WP_TONFA_FINAL_TYPE;}
static unsigned base_id(const void *p)
{
    uint32_t at=(uint32_t)p,start=(uint32_t)bases;
    return at>=start && at-start<sizeof bases && (at-start)%40u==0 ? (at-start)/40u:0;
}
static const char *family_name(const void *p)
{return tf_catalog_names[base_id(p)];}
static const char *family_description(const void *p)
{return tf_catalog_descriptions[base_id(p)];}
static void init(void)
{
    if(initialized)return;
    const uint32_t *vt=(const uint32_t *)MAIN(0x173b06c);
    for(unsigned i=0;i<2+BASE_SLOTS;i++)base_vt[i]=vt[(int)i-2];
    base_vt[2+0x18/4]=(uint32_t)final_type;
    base_vt[2+0x3c/4]=base_vt[2+0xbc/4]=(uint32_t)family_name;
    base_vt[2+0x40/4]=base_vt[2+0xc0/4]=(uint32_t)family_description;
    for(unsigned i=0;i<TF_CATALOG_BASE_COUNT;i++){
        uint8_t *p=(uint8_t *)bases[i];
        for(unsigned j=0;j<40;j++)p[j]=tf_catalog_base_seed[i][j];
        /* L2-C2 BEGIN: D74 removes donor innate switches, not GU stats. */
        p[26]=0;p[27]=0;
        /* L2-F1M: native DB vslot30/11d280 reads the model at+8. */
        FIELD(uint16_t,p,8)=tf_catalog_model_appearance(i);
        /* L2-C2 END */
        bases[i][0]=(uint32_t)(base_vt+2);
    }
    /* L2-G1 BEGIN: append only approved extra links into checked empty slots.
     * Existing core derive pairs are preserved byte for byte. H owns disabled
     * family/link exposure; these are the complete approved schema links. */
    for(unsigned i=0;i<79;i++){
        unsigned parent=tf_g1_derive_pairs[i][0];
        uint8_t *b=(uint8_t *)bases[parent];
        for(unsigned slot=0;slot<5;slot++)if(!b[33+slot]){
            b[28+slot]=tf_g1_derive_pairs[i][1];
            b[33+slot]=tf_g1_derive_pairs[i][2];break;
        }
    }
    /* L2-G1 END */
    /* L2-H BEGIN: masked runtime derives retain canonical seed/identity data. */
#ifdef WP_TF_H_COHORT
    for(unsigned id=1;id<TF_CATALOG_BASE_COUNT;id++){
        uint8_t *b=(uint8_t *)bases[id];
        unsigned out=0;
        for(unsigned slot=0;slot<5;slot++)if(tf_h_family_enabled(b[33+slot])){
            b[28+out]=b[28+slot];b[33+out]=b[33+slot];out++;
        }
        /* Native70ac34 stops at the FIRST zero child, so preserve a dense,
         * stable-order view instead of leaving holes after a disabled edge. */
        for(;out<5;out++){b[28+out]=0;b[33+out]=0;}
    }
#endif
    /* L2-H END */
    /* BAL2: per-rarity Tonfa raw % (rel-R5 column, R5=100; MS table untouched). */
    static const uint8_t tf_raw_pct_by_rarity[12]={
        100,102,106,105,115,100,107,101,108,104,93,100
    };
    for(unsigned i=0;i<TF_CATALOG_LEVEL_COUNT;i++){
        uint8_t *p=(uint8_t *)levels[i];
        for(unsigned j=0;j<24;j++)p[j]=tf_catalog_level_seed[i][j];
        unsigned fam=p[8];
        if(fam>0u && fam<TF_CATALOG_BASE_COUNT){
            unsigned rarity=(unsigned)((const uint8_t *)bases[fam])[15]+1u;
            if(rarity>11u)rarity=0u;
            unsigned raw=FIELD(uint16_t,p,12);
            FIELD(uint16_t,p,12)=(uint16_t)((raw*tf_raw_pct_by_rarity[rarity]+50u)/100u);
            /* D101/D111: scale catalog element/status once by 0.55x with exact
             * hit-time rounding (per-200: 110/200, e.g. 34 -> 19) so menus and
             * combat share the effective value without double scaling. */
            for(unsigned s=0;s<2u;s++){
                unsigned ev=FIELD(uint16_t,p,16u+2u*s);
                if(ev)FIELD(uint16_t,p,16u+2u*s)=(uint16_t)((ev*110u+100u)/200u);
            }
        }
        levels[i][0]=MAIN(0x173b374);
    }
    for(unsigned i=0;i<TF_CATALOG_CREATE_COUNT;i++){
        uint8_t *p=(uint8_t *)creates[i];
        for(unsigned j=0;j<44;j++)p[j]=tf_catalog_create_seed[i][j];
        creates[i][0]=(uint32_t)MAIN(0x1768234);
    }
    for(unsigned i=0;i<TF_CATALOG_PROCESS_COUNT;i++){
        uint8_t *p=(uint8_t *)processes[i];
        for(unsigned j=0;j<36;j++)p[j]=tf_catalog_process_seed[i][j];
        processes[i][0]=(uint32_t)MAIN(0x17682e4);
    }
    initialized=1;
}
unsigned tf_catalog_loaded(void){init();return initialized;}
unsigned tf_catalog_readiness(unsigned id)
{
    if(!tf_catalog_loaded() || id>=TF_CATALOG_BASE_COUNT)return 0;
    unsigned state=TF_CATALOG_SCHEMA;
    /* L2-H BEGIN: model closure and explicit cohort jointly authorize content. */
#ifdef WP_TF_H_COHORT
    if(tf_h_family_enabled(id) && tf_catalog_model_enabled(id))state|=6u;
#endif
    /* L2-H END */
#ifdef WP_TF_CATALOG_TEST
    if(id && tf_catalog_model_enabled(id))state|=fixture_ready[id];
#endif
    return state;
}
unsigned tf_catalog_listable(unsigned id)
{return id && (tf_catalog_readiness(id)&TF_CATALOG_LISTABLE)!=0;}
unsigned tf_catalog_equippable(unsigned id)
{return id && (tf_catalog_readiness(id)&6u)==6u;}
unsigned tf_catalog_valid_level(unsigned id,unsigned lv)
{
    if(!id || id>=TF_CATALOG_BASE_COUNT)return 0;
    init();const uint8_t *b=(const uint8_t *)bases[id];
    return lv<(unsigned)b[13]+b[14];
}
unsigned tf_catalog_element(unsigned id,unsigned slot)
{return id<TF_CATALOG_BASE_COUNT && slot<2 ? tf_catalog_elements[id][slot]:0;}
/* L2-C2 BEGIN: every stat caller uses this same family/level validation. */
unsigned tf_catalog_rows(unsigned id,unsigned lv,const uint8_t **base,const uint8_t **level)
{
    if(base)*base=0;if(level)*level=0;
    if(!tf_catalog_valid_level(id,lv))return 0;
    const uint8_t *b=(const uint8_t *)bases[id];
    unsigned index=FIELD(uint16_t,b,38)+lv;
    if(index>=TF_CATALOG_LEVEL_COUNT)return 0;
    const uint8_t *l=(const uint8_t *)levels[index];
    if(l[8]!=id || l[9]!=lv+1)return 0;
    if(base)*base=b;if(level)*level=l;return 1;
}
/* L2-C2 END */
static uint8_t *get_base(void *owner,unsigned index)
{(void)owner;init();return (uint8_t *)bases[index<TF_CATALOG_BASE_COUNT?index:0];}
static uint8_t *get_level(void *owner,unsigned index)
{(void)owner;init();return (uint8_t *)levels[index<TF_CATALOG_LEVEL_COUNT?index:0];}
static uint8_t *get_create(void *owner,unsigned index)
{
    (void)owner;init();
    /* L2-H BEGIN: contiguous view, matching count, canonical backing rows. */
    if(index>=TF_H_CREATE_COUNT)return 0;
#ifdef WP_TF_H_COHORT
    index=tf_h_create_index[index];
#endif
    /* L2-H END */
    return (uint8_t *)creates[index];
}
static uint8_t *get_process(void *owner,unsigned index)
{
    (void)owner;init();
    /* L2-H BEGIN: no holes and no renumbered stored family/level identities. */
    if(index>=TF_H_PROCESS_COUNT)return 0;
#ifdef WP_TF_H_COHORT
    index=tf_h_process_index[index];
#endif
    /* L2-H END */
    return (uint8_t *)processes[index];
}
static uint32_t model_file(void *owner,unsigned part,unsigned model,unsigned family)
{
    unsigned selected=0;
    if(tf_catalog_model_owner(owner,&selected)!=1 || selected!=family ||
       model!=tf_catalog_model_appearance(family))return 0;
    return tf_catalog_model_id(family,part);
} /* L2-F1M: native part0=right, part1=left; no runtime ID arithmetic. */
static const struct wp_equipment_provider provider={WP_NS_TONFA_FINAL,
    /* L2-H BEGIN: G1 iterators and native NULL termination share one view. */
    {TF_CATALOG_BASE_COUNT,TF_CATALOG_LEVEL_COUNT,TF_H_CREATE_COUNT,TF_H_PROCESS_COUNT},
    /* L2-H END */
    {get_base,get_level,get_create,get_process},base_id,model_file};
const struct wp_equipment_provider *tf_catalog_provider(unsigned ns)
{if(ns!=WP_NS_TONFA_FINAL)return 0;init();return &provider;}
