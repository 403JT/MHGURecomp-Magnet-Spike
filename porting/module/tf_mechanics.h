#pragma once
#include "tf_engine.h"
#include "tf_hits.h"
enum tf_mechanics_domain {TF_MECH_SAMPLE,TF_MECH_ARM,TF_MECH_SHARPNESS,TF_MECH_CONTACT,TF_MECH_EVADE,TF_MECH_KAIHOU,TF_MECH_DOMAINS};
typedef struct {
 int (*sample)(struct tf_state *,TfGaugeSample *);
 /* Verified resource serializer/loader supplies GU hit id and mode capsule
  * binding; must complete native construction, ownership claim and KO write. */
 int (*arm)(struct tf_state *,unsigned slot,unsigned source_hit,const TfHitStats *,const TfEvent *);
 int (*kaihou)(struct tf_state *,unsigned source_mv);
} TfMechanicsHost;
void tf_mechanics_bind(const TfMechanicsHost *);
void tf_mechanics_init(void);
int tf_mechanics_extra(struct tf_state *,unsigned,unsigned,const void *);
uint32_t tf_mechanics_missing(unsigned);
/* Call ONLY with validated accepted/deduplicated immutable contact snapshots.
 * vtable37's three words are deliberately not treated as that ABI. */
int tf_mechanics_hit(struct tf_state *,unsigned source_hit,unsigned active_count,unsigned hit_hz,unsigned sum_hz,unsigned bonus,unsigned kenbu_target);
void tf_mechanics_evade(struct tf_state *,unsigned power,unsigned ex_success);
void tf_mechanics_kyomei(struct tf_state *,unsigned parts);
