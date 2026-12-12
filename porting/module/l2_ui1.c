/* L2-UI1: Tonfa equipment info panel page count, page builder, Page 5 badge,
 * and header MAX-level crown hooks (DECISIONS 97).
 * Types 0..24 run the native functions bit-identically. GPL-3.0-or-later. */
#include "l2_ui1.h"
#include "ms.h"

#define DB_EQUIP_TYPE 18u
#define EQUIP_ENTRY_BYTES 44u

extern uint32_t ui1_page_count_native(const void *e1, const void *e2, uint32_t flags);
extern void ui1_page_build_native(void *panel, const void *e1, const void *e2, uint32_t flags);

static int is_type25(const void *e)
{
    return e && (FIELD(uint16_t, e, 4) & 31u) == WP_TONFA_FINAL_TYPE;
}

static void copy_as_db(uint8_t dst[EQUIP_ENTRY_BYTES], const void *src)
{
    const uint8_t *s = (const uint8_t *)src;
    for (unsigned i = 0; i < EQUIP_ENTRY_BYTES; i++)
        dst[i] = s[i];
    dst[4] = (uint8_t)((dst[4] & ~0x1fu) | DB_EQUIP_TYPE);
}

/* 0x57edac (entry hook): covers 0x57edac -> 0x57eb74 -> 0x57e94c.
 * Non-25 entries return 0 for bit-identical native fallthrough. */
int wp_UI1_PANEL_PAGE_COUNT_c(uint32_t *r)
{
    const void *e1 = (const void *)r[R0];
    const void *e2 = (const void *)r[R1];
    int m1 = is_type25(e1);
    int m2 = is_type25(e2);
    if (!m1 && !m2)
        return 0;
    uint8_t c1[EQUIP_ENTRY_BYTES], c2[EQUIP_ENTRY_BYTES];
    if (m1) {
        copy_as_db(c1, e1);
        e1 = c1;
    }
    if (m2) {
        copy_as_db(c2, e2);
        e2 = c2;
    }
    r[R0] = ui1_page_count_native(e1, e2, r[R2]);
    return 1;
}

/* 0x57ee34 (entry hook): writes integer page IDs into panel+0x5c..0x84.
 * Entry pointers never escape; caller 0x57f5ac renders from real type-25 entries. */
int wp_UI1_PANEL_PAGE_BUILD_c(uint32_t *r)
{
    void *panel = (void *)r[R0];
    const void *e1 = (const void *)r[R1];
    const void *e2 = (const void *)r[R2];
    int m1 = is_type25(e1);
    int m2 = is_type25(e2);
    if (!m1 && !m2)
        return 0;
    uint8_t c1[EQUIP_ENTRY_BYTES], c2[EQUIP_ENTRY_BYTES];
    if (m1) {
        copy_as_db(c1, e1);
        e1 = c1;
    }
    if (m2) {
        copy_as_db(c2, e2);
        e2 = c2;
    }
    ui1_page_build_native(panel, e1, e2, r[R3]);
    return 1;
}

/* 0x58000c in 0x57ff24 (W22_GUARD midpoint; displaced `cmp r0,#0x15; bgt 0x5800f0`):
 * Return 1 -> 0x580014 (show Blademaster label), 2 -> 0x5800f0 (hide).
 * Signed comparison matches ARM `bgt` for all non-25 values. */
int wp_UI1_PAGE5_TYPE_LABEL_c(uint32_t *r)
{
    int32_t t = (int32_t)r[0];
    if (t == (int32_t)WP_TONFA_FINAL_TYPE)
        return 1;
    return t > 0x15 ? 2 : 1;
}

/* 0x585888 in 0x58565c (w8_observer midpoint; displaced `sub r2,r1,#7; cmp r2,#0xf`):
 * Map r1=25 -> 18 before replaying displaced instructions so native flags and
 * `blo 0x5858a8` run identically for DB and Tonfa; types 0..24 untouched. */
void wp_UI1_HEADER_LEVEL_BADGE_c(uint32_t *r)
{
    if (r[1] == WP_TONFA_FINAL_TYPE)
        r[1] = DB_EQUIP_TYPE;
}
