/* Relocated u8 icon tables; never write native index 25. */
#include "l2e_icon_tables.h"
#include "ms.h"

#define MS_ICON_ID 121u
#define TF_ICON_ID 122u

uint8_t l2e_icon_a[L2E_ICON_TABLE_LEN];
uint8_t l2e_icon_b[L2E_ICON_TABLE_LEN];
uint8_t l2e_icon_c[L2E_ICON_TABLE_LEN];

void l2e_icon_tables_init(void)
{
    const uint8_t *na = (const uint8_t *)MAIN(0x162e7dc);
    const uint8_t *nb = (const uint8_t *)MAIN(0x164ff08);
    const uint8_t *nc = (const uint8_t *)MAIN(0x165000c);
    for (unsigned i = 0; i < 26u; i++) {
        l2e_icon_a[i] = na[i];
        l2e_icon_b[i] = nb[i];
        l2e_icon_c[i] = nc[i];
    }
    l2e_icon_a[12] = (uint8_t)MS_ICON_ID;
    l2e_icon_b[12] = (uint8_t)MS_ICON_ID;
    l2e_icon_c[12] = (uint8_t)MS_ICON_ID;
    l2e_icon_a[25] = (uint8_t)TF_ICON_ID;
    l2e_icon_b[25] = (uint8_t)TF_ICON_ID;
    l2e_icon_c[25] = (uint8_t)TF_ICON_ID;
}