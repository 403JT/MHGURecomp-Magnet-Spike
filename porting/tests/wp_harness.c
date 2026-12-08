/* Synthetic engine fixtures; actual wp_core.c is linked separately. */
#include "ms.h"
uint32_t g_main_base=0x200000;
static unsigned resets, world_resets, cancel_resets, ms_calls, gs_calls;
void logf(const char *fmt,...) {(void)fmt;}
void ms_world_hits_reset(uint8_t *p) {(void)p;world_resets++;}
void ms_cancel_windows_reset(uint8_t *p) {(void)p;cancel_resets++;}
void ms_release_kind(uint8_t *p,struct ms_state *s,int live) {(void)p;(void)s;(void)live;}
void ms_shared_fx_drain(void) {}
void ms_reset(struct ms_state *s) {
    uint8_t *p=s->p;ms_world_hits_reset(p);ms_cancel_windows_reset(p);
    for (unsigned i=0;i<sizeof *s;i++) ((uint8_t *)s)[i]=0;
    s->p=p;resets++;
}
static uint32_t gs_handler(uint8_t *p) {(void)p;gs_calls++;return 22;}
static uint32_t ms_handler(uint8_t *p) {(void)p;ms_calls++;return 11;}
static uint32_t gs_table[558],ms_table[556];
void wp_test_init(void) {
    for (unsigned i=0;i<558;i++) gs_table[i]=(uint32_t)gs_handler;
    for (unsigned i=0;i<556;i++) ms_table[i]=(uint32_t)ms_handler;
    wp_init(ms_table,gs_table+2);
}
unsigned wp_test_resolve(unsigned ty,unsigned id,unsigned field) {
    struct wp_identity r=wp_resolve(ty,id);
    return field==0?r.kind:field==1?r.local_id:field==2?r.ns:wp_populated(r);
}
unsigned wp_test_stamp(uint8_t *p,unsigned value) {
    struct ms_state *s=wp_ms_of(p);if (!s) return 0;s->fired=value;return 1;
}
unsigned wp_test_read(uint8_t *p) {struct ms_state *s=wp_ms_find(p);return s?s->fired:0;}
unsigned wp_test_count(unsigned k) {return k==0?resets:k==1?world_resets:k==2?cancel_resets:k==3?ms_calls:gs_calls;}
unsigned wp_test_slot(uint8_t *p,unsigned slot) {return ((unsigned (*)(uint8_t *))(*(uint32_t **)p)[slot])(p);}
unsigned wp_test_vt(uint8_t *p,unsigned slot) {return (*(uint32_t **)p)[slot];}
unsigned wp_test_gs(unsigned slot) {return gs_table[slot+2];}
