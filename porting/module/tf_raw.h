#pragma once
#include <stdint.h>
typedef int (*TfRawOwnerMap)(uint8_t *,uint32_t *token,uint32_t *incarnation);
/* Gen6 links the actual W8 tf_body_raw_bonus. Only the authenticated roster
 * mapping is an adapter; no pointer-as-token or replacement-bonus fallback. */
void tf_raw_bind(TfRawOwnerMap);
int wp_tf_raw_dispatch_c(uint32_t *);
uint32_t tf_raw_missing(unsigned domain);
