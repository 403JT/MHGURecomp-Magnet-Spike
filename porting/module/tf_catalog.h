/* C1 schema/readiness API. No production exposure. GPL-3.0-or-later. */
#pragma once
#define TF_CATALOG_BASE_COUNT 205u
#define TF_CATALOG_LEVEL_COUNT 1553u
/* Populated by build_catalog_recipes.py (D); exposure still gated by readiness. */
#ifndef TF_CATALOG_CREATE_COUNT
#define TF_CATALOG_CREATE_COUNT 0u
#endif
#ifndef TF_CATALOG_PROCESS_COUNT
#define TF_CATALOG_PROCESS_COUNT 0u
#endif
enum tf_catalog_state { TF_CATALOG_SCHEMA=1, TF_CATALOG_LISTABLE=2, TF_CATALOG_EQUIPPABLE=4 };
const struct wp_equipment_provider *tf_catalog_provider(unsigned ns);
unsigned tf_catalog_loaded(void);
unsigned tf_catalog_readiness(unsigned family);
unsigned tf_catalog_listable(unsigned family);
unsigned tf_catalog_equippable(unsigned family);
unsigned tf_catalog_valid_level(unsigned family,unsigned packed_level);
unsigned tf_catalog_element(unsigned family,unsigned slot);
/* L2-C2: bounded schema query, separate from gameplay readiness. */
unsigned tf_catalog_rows(unsigned family,unsigned packed_level,const uint8_t **base,const uint8_t **level);
#ifdef WP_TF_CATALOG_TEST
int tf_catalog_test_set(unsigned family,unsigned state);
#endif