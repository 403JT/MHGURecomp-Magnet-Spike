/* Real M1 Tonfa equipment: Faial Vishna / Frontier 11260 / wh750.
 * Only the native ABI vtables are shared; no GS equipment data is copied.
 * GPL-3.0-or-later. */
#include "ms.h"
/* L2-C1 BEGIN: schema-only catalog link; shipping modes unchanged. */
#ifdef WP_TF_CATALOG
#include "tf_catalog.h"
#endif
/* L2-C1 END */
#include "smithy_tree.inc"
#include "tf_equipment_data.inc"
#include "wp_resource_registry.inc"
#define WP_BASE_SLOTS 90
static uint32_t s_proto_vt[2+WP_BASE_SLOTS],s_proto_base[10],s_proto_level[5];
/* L1-A BEGIN: absent final provider is handled, never donor-routed.
 * The test-only provider exists in an offline harness, not this module. */
const struct wp_equipment_provider *tf_equipment_provider(unsigned ns)
{
#ifdef WP_TF_CATALOG
    return tf_catalog_provider(ns);
#elif defined(WP_L1A_TEST_FINAL)
    extern const struct wp_equipment_provider wp_l1a_final_provider;
    if(ns==WP_NS_TONFA_FINAL)return &wp_l1a_final_provider;
#else
    (void)ns;
#endif
    return 0;
}
int tf_equipment_final_row_c(uint32_t *r,unsigned row_kind)
{
    void *owner=(void *)r[R0];unsigned index=r[R2];
    const struct wp_namespace_descriptor *d=wp_namespace(WP_NS_TONFA_FINAL);
    const struct wp_equipment_provider *p=tf_equipment_provider(WP_NS_TONFA_FINAL);
    r[R0]=0;
    if(!d ||
#ifdef WP_TF_CATALOG
       !tf_catalog_loaded() ||
#else
       !d->content_ready ||
#endif
       !p || p->ns!=d->ns || row_kind>=WP_ROW_COUNT ||
       !p->count[row_kind] || !p->get[row_kind])return 1;
    /* A level/create/process argument is a row index, NEVER a base ID. */
    if(row_kind==WP_ROW_BASE && !wp_declared(wp_resolve(d->stored_type,index)))index=0;
    /* L2-C1 BEGIN: recipe indices terminate; only base/level have dummy0. */
#ifdef WP_TF_CATALOG
    if(index>=p->count[row_kind] && row_kind>=WP_ROW_CREATE)return 1;
#endif
    if(index>=p->count[row_kind])index=0;
    /* L2-C1 END */
    r[R0]=(uint32_t)p->get[row_kind](owner,index);return 1;
}
int tf_equipment_base_identity(const void *p,struct wp_identity *id)
{
    if(!p || !id)return 0;
    if(p==(const void *)s_proto_base){
        id->kind=WP_TONFA;id->local_id=1;id->ns=WP_NS_TONFA_PROTOTYPE;return 1;
    }
    const struct wp_namespace_descriptor *d=wp_namespace(WP_NS_TONFA_FINAL);
    const struct wp_equipment_provider *provider=tf_equipment_provider(WP_NS_TONFA_FINAL);
    if(!d ||
#ifdef WP_TF_CATALOG
       !tf_catalog_loaded() ||
#else
       !d->content_ready ||
#endif
       !provider || provider->ns!=d->ns || !provider->base_id)return 0;
    unsigned n=provider->base_id(p);
    *id=wp_resolve(d->stored_type,n);return wp_is_tonfa(*id) && wp_populated(*id);
}
int tf_equipment_is_base(const void *p)
{struct wp_identity id;return tf_equipment_base_identity(p,&id);}
int tf_equipment_final_model_file(uint32_t *r,struct wp_identity id)
{
    void *hunter=(void *)r[R0];unsigned part=r[R2],model=r[R3];r[R0]=0;
    const struct wp_equipment_provider *p=tf_equipment_provider(id.ns);
    if(id.ns==WP_NS_TONFA_FINAL && wp_is_tonfa(id) && wp_populated(id) && p && p->ns==id.ns && p->model_file)
        r[R0]=p->model_file(hunter,part,model,wp_base_id(id));
    return 1;
}
/* L1-A END */

static unsigned proto_type(void) {return TF_EQUIPMENT_TYPE;}
static const char *proto_name(void) {return tf_name;}
static const char *proto_desc(void) {return tf_description;}

/* Explicit per-kind balance seam: faithful first, independent of MS_BALANCE. */
unsigned tf_equipment_balance_raw(unsigned raw)
{return (raw*TF_EQUIPMENT_RAW_PERCENT+50u)/100u;}

int wp_tonfa_stub_base(uint32_t *r,struct wp_identity id)
{
    if (id.ns!=WP_NS_TONFA_PROTOTYPE || !wp_is_tonfa(id) || !wp_populated(id)) return 0;
    const uint32_t *vt=(const uint32_t *)MAIN(0x173791c);
    for (unsigned i=0;i<2+WP_BASE_SLOTS;i++) s_proto_vt[i]=vt[(int)i-2];
    s_proto_vt[2+0x18/4]=(uint32_t)proto_type;
    s_proto_vt[2+0x3c/4]=s_proto_vt[2+0xbc/4]=(uint32_t)proto_name;
    s_proto_vt[2+0x40/4]=s_proto_vt[2+0xc0/4]=(uint32_t)proto_desc;
    uint8_t *row=(uint8_t *)s_proto_base;
    for (unsigned i=0;i<sizeof tf_base_template;i++) row[i]=tf_base_template[i];
    *(uint32_t **)row=s_proto_vt+2;
    FIELD(uint32_t,row,4)=wp_base_id(id);
    FIELD(uint16_t,row,24)=(uint16_t)wp_base_id(id);
    FIELD(uint16_t,row,38)=TF_EQUIPMENT_LEVEL_FIRST;
    r[R0]=(uint32_t)row;return 1;
}
int wp_tonfa_stub_level(uint32_t *r)
{
    uint8_t *row=(uint8_t *)s_proto_level;
    for (unsigned i=0;i<sizeof tf_level_template;i++) row[i]=tf_level_template[i];
    FIELD(uint32_t,row,0)=MAIN(0x1737c24);
    FIELD(uint32_t,row,4)=TF_EQUIPMENT_LEVEL_FIRST;
    struct wp_identity id={WP_TONFA,1,WP_NS_TONFA_PROTOTYPE};
    row[8]=(uint8_t)wp_base_id(id);
    FIELD(uint16_t,row,12)=(uint16_t)tf_equipment_balance_raw(FIELD(uint16_t,row,12));
    r[R0]=(uint32_t)row;return 1;
}

/* 0xf4724, vt+0x80: immutable private row identity, never mKireType alone.
 * Native rows, MS rows and copies of native rows retain the native reader. */
int wp_tf_equipment_kire_slash_c(uint32_t *r)
{
    if (r[R0]!=(uint32_t)s_proto_level || r[R1]>=7) return 0;
    r[R0]=tf_sharpness[r[R1]];return 1;
}

/* 0x4ea0dc kind 0 = class / kind 1 = model. wh750 has no model bank.
 * The class ID is W2's existing registry allocation; loading/cues belong to
 * the future Tonfa sound-runtime package, not this equipment package. */
int tf_equipment_sound_file(uint32_t *r,struct wp_identity id)
{
    if (!wp_is_tonfa(id) || !wp_populated(id)) return 0;
    r[R0]=r[R3]==0 ? WP_RES_TF_SOUND_CLASS:0;return 1;
}
