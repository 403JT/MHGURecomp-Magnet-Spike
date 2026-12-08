/* L2-D: smithy create-list level branch for weapon type 25 (type-7 == 18).
 * Continuation hook at 0x6f95ec; does not alter r0-r12 beyond branch routing.
 * GPL-3.0-or-later. */
#include "ms_forge_list_level.h"

int wp_L2_D_LIST_LEVEL_TYPE25_c(uint32_t *r)
{
    unsigned t = (unsigned)(r[2] & 0xffffu);
    if (t == 18u)
        return 1; /* 0x6f95f4: store row Lv-1 at list +0xd0 */
    if (t > 14u)
        return 2; /* displaced bhi -> 0x6f9604 */
    return 1;
}