/* L2-F1M explicit data relationships. Native part0=right, part1=left.
 * IDs, names and readiness come from the same generated ARC closure.
 * GPL-3.0-or-later. */
#include "ms.h"
#include "tf_catalog_models.h"
#ifdef WP_TF_CATALOG
#include "tf_catalog.h"
#endif
struct model_row {uint16_t family,appearance;uint32_t left,right;unsigned enabled;const char *path;};
static const struct model_row models[]={
#include "tf_catalog_models.inc"
};
static const struct model_row *model(unsigned family)
{
    if(!family || family>=sizeof models/sizeof models[0])return 0;
    const struct model_row *r=models+family;
    return r->family==family ? r:0;
}
unsigned tf_catalog_model_enabled(unsigned family)
{const struct model_row *r=model(family);return r && r->enabled;}
unsigned tf_catalog_model_appearance(unsigned family)
{const struct model_row *r=model(family);return r?r->appearance:0;}
uint32_t tf_catalog_model_id(unsigned family,unsigned part)
{
    const struct model_row *r=model(family);
    return r && r->enabled && part<2 ? (part?r->left:r->right):0;
}
const char *tf_catalog_model_path(unsigned family,unsigned appearance)
{
    const struct model_row *r=model(family);
    return r && r->enabled && r->appearance==appearance ? r->path:0;
}
int tf_catalog_model_owner(const void *hunter,unsigned *family)
{
    if(family)*family=0;
    if(!hunter)return 0;
    const uint8_t *info=FIELD(const uint8_t *,hunter,0x13c4);
    if(!info || info[0x4d4]!=MS_CLASS)return 0;
    /* FIX2 (Bug 6): cPlayerInfo holds 7 equipment records (k=0..6, stride 44 B;
     * k=7 is base_weapon_raw/affinity at info+0x150/+0x152). Match wp_info's
     * first-custom-weapon semantics so an MS at k=0 never falls through. */
    for(unsigned k=0;k<7;k++){
        unsigned packed=FIELD(uint16_t,info,0x1c+44*k);
        unsigned type=packed&31u;
        if(!wp_custom_type(type))continue;
        if(type!=WP_TONFA_FINAL_TYPE)return 0;
        unsigned id=FIELD(uint16_t,info,0x1e + 44*k);
        if(family)*family=id;
#ifdef WP_TF_CATALOG
        return tf_catalog_model_enabled(id) && tf_catalog_equippable(id) &&
               tf_catalog_valid_level(id,(packed>>5)&31u) ? 1:-1;
#else
        return -1;
#endif
    }
    return 0;
}
