/* L2-LIVE2: catalog Tonfa 3D model, smithy preview, forge header, and box sort.
 * GPL-3.0-or-later. */
#pragma once
#include <stdint.h>

#define L2_LIVE2_HEADER_NATIVE_LEN 36u
#define L2_LIVE2_HEADER_LEN        37u
#define L2_LIVE2_HEADER_TONFA_ID   36u

struct l2_live2_header_entry {
    uint32_t group;
    int16_t table;
    int16_t msg;
    uint32_t pad;
};

extern struct l2_live2_header_entry l2_live2_header_table[L2_LIVE2_HEADER_LEN];

void l2_live2_init(void);
int  wp_L2_LIVE2_MODEL_SYNC_TYPE25_c(uint32_t *r);
void wp_L2_LIVE2_PREVIEW_MODE_TYPE25_c(uint32_t *r);
void wp_L2_LIVE2_PREVIEW_XFORM_TYPE25_c(uint32_t *r);
int  wp_L2_LIVE2_PREVIEW_PART1_TYPE25_c(uint32_t *r);
void wp_L2_LIVE2_PREVIEW_CAM_TYPE25_c(uint32_t *r);
int  wp_L2_LIVE2_FORGE_HEADER_TYPE25_c(uint32_t *r);
int  wp_L2_LIVE2_BOX_SORT_TYPE25_c(uint32_t *r);
