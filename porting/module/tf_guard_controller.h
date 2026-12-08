/* Source group2 guard controllers; native tag18 is only a dispatch key. */
#pragma once
#include <stdint.h>
struct tf_state;
typedef struct { int32_t counter; } TfGuardController;
int tf_guard_controller_action(unsigned);
int tf_guard_begin(struct tf_state *);
int tf_guard_recoil(struct tf_state *,unsigned);
int tf_guard_pass(struct tf_state *,uint32_t,unsigned);
float tf_guard_recoil_delta(float,unsigned);
