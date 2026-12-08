/* W31: Kaihou fixed boom on Path A (delivery builds only). */
#pragma once
#include <stdint.h>
struct tf_state;
#define TF_KAIHOU_DELAY_TICKS 36u
#define KAIHOU_TAIL_BASE 56u /* words 56..63 in g_tf_ryuki_delivery_tail */
#define KAIHOU_TAIL_FAIL0 59u
#define KAIHOU_TAIL_FAIL1 60u
enum TfKaihouFailStage {
    TF_KAIHOU_FAIL_NONE = 0,
    TF_KAIHOU_FAIL_BAD_CONTACT = 1,
    TF_KAIHOU_FAIL_TICK_AREA = 2,
    TF_KAIHOU_FAIL_TICK_MON = 3,
    TF_KAIHOU_FAIL_AUX_PTR = 10,
    TF_KAIHOU_FAIL_AUX_A6D = 11,
    TF_KAIHOU_FAIL_AUX_MGR = 12,
    TF_KAIHOU_FAIL_AUX_COEFF = 13,
    TF_KAIHOU_FAIL_AUX_MV = 14,
    TF_KAIHOU_FAIL_AUX_DISPATCH = 15,
    TF_KAIHOU_FAIL_ARM_COEFF = 16,
    TF_KAIHOU_FAIL_ARM_MV = 17,
};
#define TF_RYUKI_KAIHOU_COEFF_IX 3u /* coeff words 48..63; rows 0..2 for Ryuki plans */
enum TfKaihouDeliveryState {
    TF_KAIHOU_IDLE = 0,
    TF_KAIHOU_ARMED = 1,
    TF_KAIHOU_WAIT = 2,
    TF_KAIHOU_FIRED = 3,
    TF_KAIHOU_CANCEL = 4,
};
void tf_kaihou_delivery_init(void);
void tf_kaihou_delivery_note_contact(struct tf_state *s, uint32_t mon, uint32_t attack, unsigned hit, unsigned bucket);
int tf_kaihou_delivery_schedule(struct tf_state *s, unsigned target_hp);
void tf_kaihou_delivery_tick(struct tf_state *s, uint32_t source_tick, uint8_t area);
void tf_kaihou_delivery_cancel_mon(uint32_t mon);