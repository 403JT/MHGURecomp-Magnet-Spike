/* H: accepted early equip guards. Never route native/MS/alias by class alone.
 * GPL-3.0-or-later. */
#include "ms.h"
#include "tf_catalog_guard.h"
static int final_entry(const void *entry)
{return entry && (FIELD(uint16_t,entry,4)&31u)==WP_TONFA_FINAL_TYPE;}
static int reject(uint32_t *r){r[0]=0;return 1;}
int wp_L2_H_EQUIP_DIRECT_ENTRY_c(uint32_t *r)
{
    const void *entry=(const void *)r[1];
    if(!final_entry(entry))return 0;
#ifdef WP_TF_CATALOG
    /* Native incompatibility/unequip builds a typed-empty record and passes
     * indexFFFF. Allow that operation; an ID0 box row is not a valid weapon. */
    if(r[0] && r[2]==65535u && !(FIELD(uint16_t,entry,4)&0x3e0u)){
        unsigned empty=1;for(unsigned i=6;i<40;i++)if(FIELD(uint8_t,entry,i))empty=0;
        if(empty)return 0;
    }
#endif
    if(!r[0] || !tf_g1_entry_ready(entry))return reject(r);
    /* L2-LIVE2: smithy preview calls 0x26e964 with r3=1, skipping native
     * cEquipInfo+0x4d4 class assignment; normalize ready Tonfa to MS_CLASS. */
    if(r[3]==1u)FIELD(uint8_t,(void *)r[0],0x4d4)=MS_CLASS;
    return 0;
}
int wp_L2_H_EQUIP_BOX_INDEX_c(uint32_t *r)
{
    const void *info=(const void *)r[0];
    if(!info)return 0; /* native/non-final invalid-pointer behavior unchanged */
    void *owner=*(void **)MAIN(0x1856fe8);if(!owner)return 0;
    unsigned inventory=FIELD(uint8_t,info,0x4d4)==15u;
    typedef const void *(*get_t)(void *,unsigned,unsigned);
    const void *entry=FN(get_t,0x143894)(owner,inventory,r[1]);
    if(!final_entry(entry))return 0;
    if(inventory || !tf_g1_entry_ready(entry))return reject(r);
    return 0;
}
