/* L2-LIVE2: catalog Tonfa 3D model, smithy preview, forge header, and box sort.
 * Every hook is a mid-function full-frame trampoline (w8_observer / w22_guard)
 * using jump_main continuations; types 0..24 execute bit-identical to native.
 * GPL-3.0-or-later. */
#include "l2_live2.h"
#include "l2e_category.h"
#include "ms.h"

#define DB_EQUIP_TYPE 18u
#define DB_PART1_OFF  10u /* 18 - 8; bit 10 set in 0x2755 mask at 0x4adcb0 */

struct l2_live2_header_entry l2_live2_header_table[L2_LIVE2_HEADER_LEN];

void l2_live2_init(void)
{
    const struct l2_live2_header_entry *native =
        (const struct l2_live2_header_entry *)MAIN(0x16306e0);
    for (unsigned i = 0; i < L2_LIVE2_HEADER_NATIVE_LEN; i++)
        l2_live2_header_table[i] = native[i];
    l2_live2_header_table[L2_LIVE2_HEADER_TONFA_ID].group = 1u;
    l2_live2_header_table[L2_LIVE2_HEADER_TONFA_ID].table = 14;
    l2_live2_header_table[L2_LIVE2_HEADER_TONFA_ID].msg = (int16_t)L2E_SHOP_TONFA_LABEL;
    l2_live2_header_table[L2_LIVE2_HEADER_TONFA_ID].pad = 0u;
}

/* 0x2874cc in cHunter::syncWeaponModel (0x287454):
 * Native rejects eq_type > 21 at 0x2874d4..d8. Admit eq_type 25 directly to
 * 0x2874dc (which calls 0x13f03c -> vt+0x30 -> 0x2899fc for slots 7 and 8). */
int wp_L2_LIVE2_MODEL_SYNC_TYPE25_c(uint32_t *r)
{
    if (r[0] != WP_TONFA_FINAL_TYPE)
        return 0;
    r[0] = WP_TONFA_FINAL_TYPE - 7u;
    r[6] = 0u;
    return 1; /* jump_main -> 0x2874dc */
}

/* 0x4add38 in smithy/equip 3D preview (0x4ad8cc):
 * Native compares eq_type < 0x16 for weapon preview mode 2. Map 25 -> 18
 * before replaying `cmp r1,#0x16; mov r2,#3` so APSR LO flags match native. */
void wp_L2_LIVE2_PREVIEW_MODE_TYPE25_c(uint32_t *r)
{
    if (r[1] == WP_TONFA_FINAL_TYPE)
        r[1] = DB_EQUIP_TYPE;
}

/* 0x4adc54 in smithy/equip 3D preview (0x4ad8cc):
 * Native indexes 64-byte weapon transform table by eq_type. Map 25 -> 18 (DB)
 * before replaying `add r0,r1,r0,lsl #6; mov r1,#7` to stay strictly in bounds. */
void wp_L2_LIVE2_PREVIEW_XFORM_TYPE25_c(uint32_t *r)
{
    if (r[0] == WP_TONFA_FINAL_TYPE)
        r[0] = DB_EQUIP_TYPE;
}

/* 0x4adc9c in smithy/equip 3D preview (0x4ad8cc):
 * Native tests (eq_type - 8) <= 13 and bitmask 0x2755 for part-1 (slot 8)
 * visibility. Map eq_type 25 -> offset 10 (DB) and continue at 0x4adca4. */
int wp_L2_LIVE2_PREVIEW_PART1_TYPE25_c(uint32_t *r)
{
    if (r[4] && FIELD(uint32_t, (const void *)r[4], 0x48) == WP_TONFA_FINAL_TYPE) {
        r[0] = DB_PART1_OFF;
        return 1; /* jump_main -> 0x4adca4 */
    }
    return 0;
}

/* 0x4adf5c in smithy/equip 3D preview camera (0x4adeb8):
 * Native computes camera preset (eq_type - 6) for eq_type <= 21 else 16.
 * Map 25 -> 18 before replaying `cmp r1,#0x15; subls r1,r1,#6` -> preset 12. */
void wp_L2_LIVE2_PREVIEW_CAM_TYPE25_c(uint32_t *r)
{
    if (r[1] == WP_TONFA_FINAL_TYPE)
        r[1] = DB_EQUIP_TYPE;
}

/* 0x6f8678 in smithy create-list setup (0x6f8648):
 * Native writes (eq_type + 2) as header table ID; 25 + 2 = 27 collides with
 * Palico Scrap List. Route 25 to appended entry 36, preserving cmp r2,#5 APSR. */
int wp_L2_LIVE2_FORGE_HEADER_TYPE25_c(uint32_t *r)
{
    if ((r[6] & 0xffffu) != WP_TONFA_FINAL_TYPE)
        return 0;
    r[1] = L2_LIVE2_HEADER_TONFA_ID;
    r[3] = 0x2d5du;
    return 1; /* jump_main -> 0x6f8680 */
}

/* 0x1422ec in cEquipBox::sortByType (0x142268, D86):
 * Displaced pair is `cmp r0,#0x15; bhi 0x1423fc` (PC-relative branch replaced
 * by NOPs; callback always returns selector 1 -> 0x1422f4 or 2 -> 0x1423fc).
 * When no Tonfa is in the box, every type 0..24 executes native switch untouched
 * (bit-identical box and scratch memory). When Tonfas are present, native
 * weapons shift +1 (sl 21..8) and Tonfa takes sl 7 (after weapons, before
 * armor sl 6..2 and talisman sl 1). */
static uint8_t s_box_sort_has_tonfa;

static unsigned box_sort_weapon_sl(unsigned t)
{
    switch (t) {
    case 7u:  return 21u; /* GS */
    case 14u: return 20u; /* LS */
    case 8u:  return 19u; /* SnS */
    case 18u: return 18u; /* DB */
    case 9u:  return 17u; /* Hammer */
    case 19u: return 16u; /* HH */
    case 10u: return 15u; /* Lance */
    case 16u: return 14u; /* GL */
    case 15u: return 13u; /* SA */
    case 21u: return 12u; /* CB */
    case 20u: return 11u; /* IG */
    case 13u: return 10u; /* LBG */
    case 11u: return 9u;  /* HBG */
    case 17u: return 8u;  /* Bow */
    default:  return 0u;
    }
}

int wp_L2_LIVE2_BOX_SORT_TYPE25_c(uint32_t *r)
{
    unsigned t = r[0];
    if (r[8] == 0u) {
        const uint8_t *box = (const uint8_t *)r[11];
        unsigned found = 0u;
        if (box) {
            for (unsigned i = 0; i < 2000u; i++) {
                if ((FIELD(uint16_t, box, 0x20u + 44u * i) & 31u) == WP_TONFA_FINAL_TYPE) {
                    found = 1u;
                    break;
                }
            }
        }
        s_box_sort_has_tonfa = (uint8_t)found;
    }
    if (s_box_sort_has_tonfa) {
        if (t == WP_TONFA_FINAL_TYPE) {
            r[10] = 7u; /* sl = 7: after Bow (8), before Head armor (6) */
            return 2;   /* jump_main -> 0x1423fc */
        }
        unsigned wsl = box_sort_weapon_sl(t);
        if (wsl) {
            r[10] = wsl;
            return 2;   /* jump_main -> 0x1423fc */
        }
    }
    return t > 0x15u ? 2 : 1; /* 1 -> 0x1422f4 switch, 2 -> 0x1423fc (sl=0) */
}
