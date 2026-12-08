/* L1-B: keep stored equipment identity intact at native classification gates.
 * No final records, save migration, stat data or counter hook is supplied here.
 * GPL-3.0-or-later. */
#include "ms.h"
#include "wp_type25.h"
/* L2-C2: allow bounded schema queries without enabling equip readiness. */
#ifdef WP_TF_CATALOG
#include "tf_catalog.h"
#ifdef WP_TF_H_COHORT
#include "tf_catalog_guard.h"
#endif
#endif

static int helper(uint32_t *r,unsigned final_value)
{
    unsigned type=r[R0];
    if(type<WP_TONFA_FINAL_TYPE)return 0; /* original tables: 0..24 only */
    r[R0]=type==WP_TONFA_FINAL_TYPE?final_value:255u;return 1;
}
int wp_L1_B_SLOT_HELPER_c(uint32_t *r){return helper(r,0);}
int wp_L1_B_CLASS_HELPER_c(uint32_t *r){return helper(r,MS_CLASS);}
int wp_L1_B_WEAPON_SCALAR_c(uint32_t *r)
{
    if(r[R0]<WP_TONFA_FINAL_TYPE)return 0;
    r[R0]=r[R0]==WP_TONFA_FINAL_TYPE;return 1;
}
int wp_L1_B_WEAPON_ENTRY_c(uint32_t *r)
{
    const uint8_t *entry=(const uint8_t *)r[R0];
    if(!entry){r[R0]=0;return 1;}
    unsigned type=FIELD(uint16_t,entry,4)&31u;
    if(type<WP_TONFA_FINAL_TYPE)return 0;
    r[R0]=type==WP_TONFA_FINAL_TYPE;return 1;
}

/* Full-frame observers change only a transient table index. Native r1 keeps
 * all packed level/flag bits and r0 remains the actual base row. */
static void slot_index(uint32_t *r)
{
    if(r[3]==WP_TONFA_FINAL_TYPE)r[3]=18; /* DB/native slot category zero */
    else if(r[3]>WP_TONFA_FINAL_TYPE)r[3]=0; /* native invalid sentinel */
}
void wp_L1_B_SLOT_INLINE_c(uint32_t *r,const uint32_t *sp)
{(void)sp;slot_index(r);}
void wp_L1_B_FREE_SLOTS_INLINE_c(uint32_t *r,const uint32_t *sp)
{(void)sp;slot_index(r);}
void wp_L1_B_BM_SELECTOR_c(uint32_t *r,const uint32_t *sp)
{
    (void)sp;
    if(r[0]==WP_TONFA_FINAL_TYPE)r[0]=18;
    /* Always continue through native sub/cmp and the entire armor loop. */
}

static int base_route(uint32_t *r,unsigned id)
{
#ifdef WP_TF_CATALOG
    const uint8_t *entry=(const uint8_t *)r[R1],*base=0,*level=0;
    unsigned packed=entry?FIELD(uint16_t,entry,4):0;
    r[R0]=entry && tf_catalog_rows(id,(packed>>5)&31u,&base,&level)?(uint32_t)base:0;return 1;
#else
    const struct wp_namespace_descriptor *d=wp_namespace(WP_NS_TONFA_FINAL);
    if(!d || !d->content_ready){r[R0]=0;return 1;}
    /* The A provider bounds the selected base ID and supplies its own dummy0.
     * Never retype the actual entry or route a final lookup to a donor. */
    uint32_t route[8]={r[R0],WP_TONFA_FINAL_TYPE,id,0,0,0,0,0};
    tf_equipment_final_row_c(route,WP_ROW_BASE);r[R0]=route[R0];return 1;
#endif
}
int wp_L1_B_BASE_WRAPPER_c(uint32_t *r)
{
    const uint8_t *entry=(const uint8_t *)r[R1];
    if(!entry){r[R0]=0;return 1;}
    if((FIELD(uint16_t,entry,4)&31u)!=WP_TONFA_FINAL_TYPE)return 0;
    return base_route(r,FIELD(uint16_t,entry,6));
}
int wp_L1_B_APPEARANCE_WRAPPER_c(uint32_t *r)
{
    const uint8_t *entry=(const uint8_t *)r[R1];
    if(!entry){r[R0]=0;return 1;}
    if((FIELD(uint16_t,entry,4)&31u)!=WP_TONFA_FINAL_TYPE)return 0;
#ifndef WP_TF_CATALOG
    const struct wp_namespace_descriptor *d=wp_namespace(WP_NS_TONFA_FINAL);
    if(!d || !d->content_ready){r[R0]=0;return 1;}
#else
    const uint8_t *b=0,*l=0;unsigned packed=FIELD(uint16_t,entry,4);
    if(!tf_catalog_rows(FIELD(uint16_t,entry,6),(packed>>5)&31u,&b,&l)){r[R0]=0;return 1;}
#endif
    typedef unsigned (*appearance_t)(const uint8_t *);
    return base_route(r,FN(appearance_t,0xdb09c)(entry)&0xffffu);
}
int wp_L1_B_BOX_CLASS_c(uint32_t *r)
{
    const uint8_t *box=(const uint8_t *)r[R0];unsigned index=r[R1];
    if(!box || index>=2000u){r[R0]=255;return 1;}
    unsigned type=FIELD(uint16_t,box,0x20u+44u*index)&31u;
    if(type<WP_TONFA_FINAL_TYPE)return 0;
    /* L2-H BEGIN: unready identities have no valid melee/ranged box group. */
#ifdef WP_TF_H_COHORT
    if(type==WP_TONFA_FINAL_TYPE && !tf_g1_entry_ready(box+0x1cu+44u*index)){
        r[R0]=255u;return 1;
    }
#endif
    /* L2-H END */
    /* L2-F1M: native145b58 is melee0/ranged1, not cHunter class.
     * Both native callers7203d4/7203e4 compare this group for the equip prompt. */
    r[R0]=type==WP_TONFA_FINAL_TYPE?0u:255u;return 1;
}
