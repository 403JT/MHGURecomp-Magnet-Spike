/* L2-E-A: sixteen forge categories (MS + Tonfa). GPL-3.0-or-later. */
#ifndef L2E_CATEGORY_H
#define L2E_CATEGORY_H
#include <stdint.h>
#define L2E_FORGE_COUNT 16u
#define L2E_LABEL_SLOTS 21u
#define L2E_SHOP_TONFA_LABEL 207u
extern const uint8_t l2e_forge_order[L2E_FORGE_COUNT];
extern const uint16_t l2e_forge_label[L2E_LABEL_SLOTS];
extern uint32_t l2e_shop_icons[10];
void l2e_forge_tables_init(void);
void l2e_forge_text_loaded(uint8_t *m, const char *name, uint32_t lang);
int wp_L2_E_CATEGORY_LITERAL_c(uint32_t *r);
#endif