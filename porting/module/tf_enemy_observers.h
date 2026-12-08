#pragma once
#include "tf_procs.h"
enum TfHeadRoute { TF_HEAD_OTHER,TF_HEAD_KIND2,TF_HEAD_PLAYER,TF_HEAD_KIND4,TF_HEAD_NONHUNTER };
typedef struct {
 uint32_t route,monster,attack,bdd,computed_ko,owner_hint;
 const uint32_t *registers,*native_sp;
} TfHeadNativeContext;
/* Supplies authenticated stable source identity for ANY weapon, not just TF.
 * Must validate native attack owner/arm/replay identity and source eligibility.
 * Context/target/HZ/part/computed-KO are immutable native observations. */
typedef int (*tf_head_source_observer)(const TfHeadNativeContext *,TfHeadContact *);
void tf_enemy_head_bind(tf_head_source_observer);
int tf_head_native_submit(const TfHeadContact *,unsigned canonical_part,unsigned canonical_hz);
void tf_enemy_head_observe(unsigned,const uint32_t *full_registers,const uint32_t *native_sp);
int tf_enemy_launch_owned(uint32_t attack,uint32_t victim);
