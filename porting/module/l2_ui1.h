/* L2-UI1: Tonfa equipment info panel hooks (DECISIONS 97/110/111).
 * Types 0..24 execute native paths bit-identically. GPL-3.0-or-later. */
#ifndef L2_UI1_H
#define L2_UI1_H
#include <stdint.h>
int wp_UI1_PANEL_PAGE_COUNT_c(uint32_t *r);
int wp_UI1_PANEL_PAGE_BUILD_c(uint32_t *r);
int wp_UI1_PAGE5_TYPE_LABEL_c(uint32_t *r);
void wp_UI1_HEADER_LEVEL_BADGE_c(uint32_t *r);
#endif
