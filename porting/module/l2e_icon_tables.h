/* L2-E-A: private type-icon tables (index 25 safe). GPL-3.0-or-later. */
#ifndef L2E_ICON_TABLES_H
#define L2E_ICON_TABLES_H
#include <stdint.h>
#define L2E_ICON_TABLE_LEN 32u
extern uint8_t l2e_icon_a[L2E_ICON_TABLE_LEN];
extern uint8_t l2e_icon_b[L2E_ICON_TABLE_LEN];
extern uint8_t l2e_icon_c[L2E_ICON_TABLE_LEN];
void l2e_icon_tables_init(void);
#endif