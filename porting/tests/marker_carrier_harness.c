/* Compiled ARM Unicorn regression harness for marker/shot carrier lifecycle (Issue #4A):
 * tests fx_follow timeout reset (+0x1ac = 0), fx_stop deferred kill when child uEff has
 * unit_state == 0, immediate kill when unit_state >= 1 or kids == 0, and rapid-motion
 * repost gating. GPL-3.0-or-later. */
#ifndef MS_TEST_SOURCE
#define MS_TEST_SOURCE "ms_act.c"
#endif
#include MS_TEST_SOURCE

uint32_t g_main_base = 0x200000;
int ms_monster_pin_begin(uint8_t *p, uint8_t *m) { (void)p; (void)m; return 1; }
int ms_monster_pin_valid(uint8_t *p, uint8_t *m) { (void)p; (void)m; return 1; }
void ms_monster_pin_end(uint8_t *p) { (void)p; }
void logf(const char *fmt, ...) { (void)fmt; }
void __aeabi_memclr4(void *p, uint32_t n)
{
    volatile uint8_t *out = p;
    while (n--) *out++ = 0;
}

void test_mc_at(uint8_t *p, struct ms_carrier *c, const float *t) { fx_at(p, MS_FXQ_MARKER, t, 0, c); }
void test_mc_follow(uint8_t *p, struct ms_carrier *c, const float *t, const float *params)
{
    fx_follow(p, MS_FXQ_MARKER, t, 0, c, params[0], params[1]);
}
void test_mc_stop(struct ms_carrier *c) { fx_stop(c, "test"); }
void test_mc_kill_tick(void) { fx_kill_tick(); }
