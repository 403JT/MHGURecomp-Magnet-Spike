/* W30: offline Ryuki burst delivery prototype (gen25 base). Player builds stay OFF. */
#pragma once
#include "tf_engine.h"
#include "tf_enemy.h"
enum TfRyDeliveryOutcome {
    TF_RY_DELIVERY_OFF = 0,
    TF_RY_DELIVERY_SKIPPED = 1,
    TF_RY_DELIVERY_QUEUED = 2,
    TF_RY_DELIVERY_COMMITTED = 3,
    TF_RY_DELIVERY_REJECTED = 4,
    TF_RY_DELIVERY_DOUBLE = 5,
    TF_RY_DELIVERY_MODEL_FAIL = 6,
    TF_RY_DELIVERY_VERIFY_FAIL = 7,
};
enum TfRyDeliveryOutcome tf_ryuki_delivery_burst(const TfRyEnemy *s, const TfRyNonce *nonce, unsigned preview_hp);
void tf_ryuki_delivery_init(void);
void tf_ryuki_delivery_capture_lock(const TfRyEnemy *s, const TfRyContact *c, struct tf_state *hunter);
#ifdef WP_TF_RYUKI_DELIVERY
/* Single owned-aux hit with MV search; does not use Ryuki lock/plan state. Returns native damage observed. */
uint32_t tf_ryuki_delivery_stable_bdd(uint32_t mon, uint32_t contact_bdd);
/* Sample MV at arm (contact context); fire uses frozen coeffs — row TF_RYUKI_KAIHOU_COEFF_IX only. */
int tf_ryuki_delivery_kaihou_arm(uint32_t mon, uint32_t bdd, unsigned target_hp, uint32_t hunter, uint32_t record,
                                 const void *attack_src, unsigned attack_bytes, uint16_t *mv_out,
                                 unsigned *pred_out);
int tf_ryuki_delivery_kaihou_fire(uint32_t mon, uint32_t bdd, uint16_t mv, unsigned *dmg_out);
#endif
/* Delivery diagnostic tail: 64 u32 words immediately after the W25 576-word block (schema 3). */
extern volatile uint32_t g_tf_ryuki_delivery_tail[64];
/* Per-part native coeff evidence (design 4): 16 words × up to 4 parts. */
extern volatile uint32_t g_tf_ryuki_delivery_coeff[64];