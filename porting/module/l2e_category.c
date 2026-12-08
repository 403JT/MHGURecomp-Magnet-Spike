/* L2-E-A: forge category menu extension (ordinal 15 -> equipment type 25). */
#include "l2e_category.h"
#include "l2_live2.h"
#include "ms.h"

#define MS_ICON_ID 121
#define TF_ICON_ID 122
#define TF_TYPE 25

/* GU order through page 2, then MS (12) and Tonfa (25) on page 3. */
const uint8_t l2e_forge_order[L2E_FORGE_COUNT] = {
    7, 14, 8, 18, 9, 19, 10, 16, 15, 21, 20, 13, 11, 17, MS_TYPE, TF_TYPE
};
const uint16_t l2e_forge_label[L2E_LABEL_SLOTS] = {
    2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 206, 207, 207, 207, 207, 207, 207
};
static const uint8_t s_weapon_icons[L2E_LABEL_SLOTS] = {
    0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x43, 0x45, 0x44, 0x3f,
    0x41, 0x42, MS_ICON_ID, TF_ICON_ID, 0x46, 0x47, 0x49, 0x48, 0x4a
};
uint32_t l2e_shop_icons[10];

void l2e_forge_tables_init(void)
{
    const uint32_t *gu = (const uint32_t *)MAIN(0x176f3e4);
    for (int k = 0; k < 10; k++) l2e_shop_icons[k] = gu[k];
    l2e_shop_icons[8] = (uint32_t)(uintptr_t)s_weapon_icons;
    l2_live2_init();
}

static int name_is(const char *s, const char *base)
{
    while (*base) if (*s++ != *base++) return 0;
    return *s == 0 || *s == '_';
}

typedef void *(*res_alloc_t)(void *res, uint32_t size);

void l2e_forge_text_loaded(uint8_t *m, const char *name, uint32_t lang)
{
    (void)lang;
    if (!name_is(name, "LbShop_EqMakeMsg")) return;
    uint32_t count = FIELD(uint32_t, m, 0x88);
    const char **old = FIELD(const char **, m, 0x98);
    /* L2-LIVE1: MS has appended index 206; Tonfa needs index 207 / count 208. */
    if (!old || count != L2E_SHOP_TONFA_LABEL) return;
    const char **arr = ((res_alloc_t)(*(uint32_t **)m)[0x40 / 4])(m, (count + 1) * 4);
    if (!arr) return;
    for (uint32_t i = 0; i < count; i++) arr[i] = old[i];
    arr[count] = "Tonfa";
    FIELD(const char **, m, 0x98) = arr;
    FIELD(uint32_t, m, 0x88) = count + 1;
    logf("l2e: forge label %u appended to %s", L2E_SHOP_TONFA_LABEL, name);
}

int wp_L2_E_CATEGORY_LITERAL_c(uint32_t *r)
{
    unsigned ord = r[R0] & 0xffu;
    /* L2-LIVE1: native/MS ordinals replay the original relocated lookup. */
    if (ord != L2E_FORGE_COUNT - 1u) return 0;
    r[R0] = l2e_forge_order[ord];
    return 1;
}
