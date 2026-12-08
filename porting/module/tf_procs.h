/* W8 source-matched proc state. Native adapters are separately proved/gated. */
#pragma once
#include "tf_enemy.h"
typedef struct {
 uint32_t max_hp,part_max,alive,area,cut_active,head_part,head_hz,head_valid;
 float aura_scale;
} TfProcSnapshot;
typedef struct {
 uint32_t owner,generation,hunter,area,alive,eligible;
 /* Squared cm to nearest eligible active monster part/bone, not guessed
  * distance to root. All hunters/weapons are eligible, not Tonfa only. */
 float distance_squared;
} TfProcRecipient;
typedef struct {
 TfEnemyKey key; TfRyHitId id;
 uint32_t attack,hunter,part,hz,computed_ko,hz_ko,accepted,source_eligible;
} TfHeadContact;
typedef struct {
 int (*clock)(uint32_t *absolute_source_tick);
 int (*snapshot)(const TfEnemyKey *,uint32_t part,TfProcSnapshot *);
 int (*recipient)(const TfEnemyKey *,uint32_t index,TfProcRecipient *);
 /* Positive native capped restore only; return1=request committed (including
  * cap/no-change),0=definitely not applied,-1=unknown. Idempotent by
  * (shared monster nonce,recipient incarnation); no Razor/Blunt loss policy. */
 int (*sharpness)(const TfEnemyKey *,const TfRyNonce *,const TfProcRecipient *,unsigned);
 int (*head)(const TfHeadContact *,unsigned canonical_part,unsigned canonical_hz);
 int (*bleed)(const TfEnemyKey *,const TfRyNonce *,unsigned part,unsigned damage,unsigned source_tick);
} TfProcAdapters;
int tf_procs_bind(TfRyWorld *,const TfProcAdapters *);
void tf_procs_clear(TfRyWorld *);
void tf_procs_enemy_clear(TfRyWorld *,const TfEnemyKey *);
int tf_procs_begin(TfRyWorld *,TfRyEnemy *);
void tf_procs_poll(TfRyWorld *,TfRyEnemy *,unsigned source_tick);
int tf_head_contact(TfRyWorld *,const TfHeadContact *);
int tf_body_bonus(TfRyWorld *,uint32_t owner,uint32_t generation);
int tf_body_raw_bonus(uint32_t owner,uint32_t generation);
void tf_body_clear(TfRyWorld *,uint32_t owner,uint32_t generation);
unsigned tf_ry_burst_amount(unsigned max_hp,unsigned proc);
unsigned tf_ry_bleed_amount(unsigned scaled_part_max);
