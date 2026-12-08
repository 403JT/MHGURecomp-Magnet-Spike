/* Entry points around the real weapon code (ms_act.c): the Magnetic Pin's two gates and the monster magnetisation,
 * executed as ARM under Unicorn against synthetic engine objects. */
#ifndef MS_TEST_SOURCE
#define MS_TEST_SOURCE "ms_act.c"
#endif
#include MS_TEST_SOURCE

uint32_t g_main_base = 0x200000;
void logf(const char *fmt, ...) { (void)fmt; }
void __aeabi_memclr4(void *p, uint32_t n) { volatile uint8_t *q = p; while (n--) *q++ = 0; }
void ms_apply_hit_stats(uint8_t *p, unsigned slot, unsigned hit) { (void)p; (void)slot; (void)hit; }
void ms_world_hit_armed(uint8_t *p, unsigned slot, unsigned hit, int world) { (void)p; (void)slot; (void)hit; (void)world; }
void ms_world_hits_reset(uint8_t *p) { (void)p; }
void ms_cancel_windows_reset(uint8_t *p) { (void)p; }
int ms_monster_pin_begin(uint8_t *p, uint8_t *m) { (void)p; (void)m; return 1; }
int ms_monster_pin_valid(uint8_t *p, uint8_t *m) { (void)p; (void)m; return 1; }
void ms_monster_pin_end(uint8_t *p) { (void)p; }
int ms_sound_post(uint8_t *p, unsigned slot, unsigned request) { (void)p; (void)slot; (void)request; return 1; }

static struct ms_state s_t;
struct ms_state *ms_of(uint8_t *p) { s_t.p = p; return &s_t; }
struct ms_state *ms_find(uint8_t *p) { return s_t.p == p ? &s_t : 0; }

void test_reset(uint8_t *p)
{
    volatile uint8_t *q = (volatile uint8_t *)&s_t;
    for (uint32_t i = 0; i < sizeof s_t; i++) q[i] = 0;
    s_t.p = p;
    for (int i = 0; i < MM_SLOTS; i++) s_mm[i].mon = 0;
}
void test_new_hunter(uint8_t *p) { ms_of(p)->mm_init = 0; }
void test_tick(uint8_t *p, unsigned half_ticks) { mm_tick(p, ms_of(p), half_ticks * 0.5f); }
void test_hit_window(uint8_t *m) { mm_hit(m); }
int test_ready(uint8_t *m) { return mm_ready(m); }
int test_built(uint8_t *m) { const struct ms_mm *c = mm_of(m); return c ? c->built : -1; }
int test_pins(uint8_t *m) { const struct ms_mm *c = mm_of(m); return c ? c->pins : -1; }
int test_need(uint8_t *m) { const struct ms_mm *c = mm_of(m); return c ? mm_need(c) : -1; }
void test_pinned(uint8_t *m) { mm_pinned(m); }
void test_set(uint8_t *p, unsigned field, unsigned value)
{
    struct ms_state *s = ms_of(p);
    switch (field) {
    case 0: s->mode = (uint8_t)value; break;
    case 1: s->mag[0] = (uint8_t)value; break;
    case 2: s->mag[1] = (uint8_t)value; break;
    case 3: s->mag_v[0] = (float)value; break;
    case 4: s->mag_v[1] = (float)value; break;
    case 5: s->leap_charged = (uint8_t)value; break;
    case 6: s->action = (uint16_t)value; break;
    case 7: s->pin_mon = (uint8_t *)value; break;
    case 8: s->gauge = (int32_t)value; break;
    case 9: s->pin_pending = (uint8_t *)value; break;
    case 10: s->armed[0] = (uint8_t)value; break;
    }
}
unsigned test_get(uint8_t *p, unsigned field)
{
    struct ms_state *s = ms_of(p);
    switch (field) {
    case 0: return s->mode;
    case 1: return s->mag[0];
    case 2: return s->mag[1];
    case 3: return (unsigned)s->mag_v[0];
    case 4: return (unsigned)s->mag_v[1];
    case 5: return s->leap_charged;
    case 6: return s->action;
    case 7: return (unsigned)s->pin_mon;
    case 8: return (unsigned)s->gauge;
    case 9: return (unsigned)s->pin_pending;
    }
    return 0;
}
void test_on_hit(uint8_t *p, uint8_t *atk, uint8_t *mon) { ms_on_hit(p, atk, mon, 1); }
void test_action_start(uint8_t *p, unsigned no) { action_start(p, ms_of(p), find(no)); }
void test_pin_start(uint8_t *p) { pin_start(p, ms_of(p)); }
int test_blocked(uint8_t *p, unsigned inp, unsigned st, unsigned no) { return pin_leap_blocked(ms_of(p), inp, st, no); }
unsigned test_mv(unsigned hit) { return hit < MS_NHITS ? ms_hit_mv[hit] : 0; }
void test_mag_tick(uint8_t *p, unsigned ticks) { mag_tick(p, ms_of(p), (float)ticks); }
/* a leap's two frames between its airborne flag and its upward drive */
int test_prelaunch(uint8_t *p, unsigned no)
{
    struct ms_state *s = ms_of(p);
    s->action = (uint16_t)no; s->fired = 0; s->flags = 0; s->air = 0;
    s->vert = s->grav = s->grav_t = s->fall_g = 0;
    set_air(p, s);
    return fall(p, s, 1.0f) | fall(p, s, 1.0f);
}
