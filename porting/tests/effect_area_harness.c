/* Regression entry points for the area byte of the weapon's effect posts (ms.h ms_post, ms_act.c post_at), executed as
 * ARM under Unicorn (test_effect_area.py). No game executable or game-data bytes are embedded in the tests. */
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

/* a PEL id at a world point (the shot, marker and fixed motion rows) */
void test_area_post_at(uint8_t *p, uint32_t id, const float *t) { post_at(p, id, t, 0); }
void test_area_post_at_rot(uint8_t *p, uint32_t id, const float *t, const float *rot) { post_at(p, id, t, rot); }
/* the hunter-joint posts (the hand piece, Magnetise, the charge flash): through the hunter's own request +0x2550 */
void test_area_post_n(uint8_t *p, uint32_t id, uint32_t n) { post_n_w(p, id, n); }
void test_area_effect(uint8_t *p, uint32_t id) { MS_EFFECT(p, id); }
void test_area_post_n_header(uint8_t *p, uint32_t id, uint32_t n) { ms_post_n(p, id, n); }
/* a carrier (the marker / the shot) posted at a point */
void test_area_carrier(uint8_t *p, struct ms_carrier *c, const float *t) { fx_at(p, MS_FXQ_SHOT, t, 0, c); }
