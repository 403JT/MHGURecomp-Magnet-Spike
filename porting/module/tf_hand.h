/* W3r: Tonfa hand attachment and two-layer weapon motion runtime.
 * Faithful Frontier grip/carry (10b8ec00 / 10b7ce90) and w11w + w11t0
 * auxiliary 7x7 state machine (11327650 / 113339a0 / 11333bc0 / 108ff280).
 * Tonfa hunters only; native and Magnet Spike behavior is untouched. */
#pragma once
#include <stdint.h>

typedef struct {
    uint8_t inited;
    uint8_t cur[2];
    int8_t pending[2];
    uint8_t active[2];
    uint8_t slot[2];
    uint8_t trig_mask[2];
    uint32_t last_mot[2];
    float cframe[2];
    float end_frame[2];
} TfHandState;

struct tf_state;

void tf_hand_cmd(TfHandState *h, unsigned part, unsigned cmd, unsigned mode);
void tf_hand_direct(TfHandState *h, unsigned part, uint8_t state);
void tf_hand_event(struct tf_state *s, unsigned part, unsigned cmd);
int tf_attach_c(uint32_t *r);
int wp_tf_weapon_sync_c(uint32_t *r);
int wp_tf_lobby_swap_c(uint32_t *r, uint32_t r7, uint32_t r9);
