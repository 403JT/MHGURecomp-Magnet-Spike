#pragma once
#include <stdint.h>
#include "tf_guard.h"
/* Normal module init publishes validated controller bindings, combat only. */
extern volatile uint32_t g_tf_guard_proof;
enum { TF_GUARD_REGULAR=1, TF_GUARD_GP=2 };
struct tf_guard_stats {
 uint32_t regular,gp,angle_accept,angle_reject,stamina_bypass,unsupported,faints;
};
extern struct tf_guard_stats g_tf_guard;
void tf_guard_native_init(unsigned);
unsigned tf_guard_available(void);
int tf_guard_state(uint8_t *);
int tf_guard_stamina_c(uint32_t *,void *);
int tf_guard_angle_c(uint32_t *,void *);
int tf_guard_response_c(uint32_t *,void *);
/* Requires a separately authenticated SOURCE classification. No GU flags are
 * numerically reinterpreted as Frontier microhit / chip-through identifiers. */
int tf_guard_apply_typed(uint8_t *,const TfGuardInput *,int32_t *);
