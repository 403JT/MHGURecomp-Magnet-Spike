#pragma once
#include "tf_engine.h"
struct tf_common_tag { uint16_t source,gu_tag; };
/* W0's accepted action allocation supplies this table; no private action
 * numbers are allocated in executable C. Binding validates local shape only. */
int tf_bind_common_tags(const struct tf_common_tag *,unsigned);
void tf_common_native_init(void);
unsigned tf_common_gu_action(const struct tf_state *);
int tf_common_source_action(unsigned);
int tf_common_native(struct tf_state *,unsigned,const void *);
void tf_common_native_sample(struct tf_state *);
int tf_native_queue_common(struct tf_state *,const struct tf_common_motion *);
void tf_native_root_delta(uint8_t *,const struct tf_common_move *);
/* Pending cardinal traces provide TWO transforms: GU angle -> MHF raw stick,
 * then raw stick -> MHF source-relative direction. No implicit sign equality. */
struct tf_angle_convention { uint16_t raw_origin,relative_origin; int8_t raw_sign,relative_sign; };
int tf_bind_angle_convention(const struct tf_angle_convention *);
