/* L1-B: native type classification, independent of content availability. */
#pragma once
#include <stdint.h>
int wp_L1_B_SLOT_HELPER_c(uint32_t *);
int wp_L1_B_CLASS_HELPER_c(uint32_t *);
int wp_L1_B_WEAPON_ENTRY_c(uint32_t *);
int wp_L1_B_WEAPON_SCALAR_c(uint32_t *);
int wp_L1_B_BASE_WRAPPER_c(uint32_t *);
int wp_L1_B_APPEARANCE_WRAPPER_c(uint32_t *);
int wp_L1_B_BOX_CLASS_c(uint32_t *);
void wp_L1_B_SLOT_INLINE_c(uint32_t *,const uint32_t *);
void wp_L1_B_FREE_SLOTS_INLINE_c(uint32_t *,const uint32_t *);
void wp_L1_B_BM_SELECTOR_c(uint32_t *,const uint32_t *);
