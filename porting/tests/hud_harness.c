/* The HUD (ms_hud.c, linked beside this) with the real weapon code's HUD events (ms_act.c through the pin harness's
 * stubs), executed as ARM under Unicorn against synthetic engine objects. */
#include "pin_magnet_harness.c"

static uint32_t s_resource, s_resource_calls;
void *ms_resource(uint32_t dti, const char *path)
{
    (void)dti; (void)path;
    s_resource_calls++;
    return (void *)(uintptr_t)s_resource;
}
int ms_path_has(const uint8_t *res, const char *s)     /* as ms_class.c's */
{
    for (int i = 8; i < 72 && res[i]; i++) {
        int k = 0;
        while (s[k] && i + k < 72 && res[i + k] == (uint8_t)s[k]) k++;
        if (!s[k]) return 1;
    }
    return 0;
}
void test_resource(uint32_t at) { s_resource = at; s_resource_calls = 0; }
unsigned test_resource_calls(void) { return s_resource_calls; }

void test_gauge(uint8_t *p, int n) { gauge_add(ms_of(p), n); }
void test_hud_tick(uint8_t *p, unsigned half_ticks) { hud_tick(ms_of(p), half_ticks * 0.5f); }
void test_hud_set(uint8_t *p, unsigned field, unsigned half)     /* timers in half ticks (value = half / 2) */
{
    struct ms_hud *h = &ms_of(p)->hud;
    float v = half * 0.5f;
    if (field == 0) h->clock = v;
    else if (field == 1) h->spend = v;
    else if (field < 7) h->bar[field - 2] = v;
    else if (field == 7) h->mash = v;
    else if (field < 10) h->press[field - 8] = v;
    else if (field == 10) h->finish = v;
}
int test_hud_get(uint8_t *p, unsigned field)
{
    struct ms_hud *h = &ms_of(p)->hud;
    float v = field == 0 ? h->clock : field == 1 ? h->spend : field < 7 ? h->bar[field - 2] : field == 7 ? h->mash
              : field < 10 ? h->press[field - 8] : h->finish;
    return (int)(v * 2.0f);
}
void test_qte(uint8_t *p, unsigned half) { ms_of(p)->qte = half * 0.5f; }
void test_pin_hold(uint8_t *p) { struct ms_state *s = ms_of(p); s->pin_hold = PIN_HOLD; s->pin_cd = 0; s->flags = 0x10; }
int test_pin_tick(uint8_t *p, unsigned no) { return pin_tick(p, ms_of(p), 1.0f, no); }
void test_marker_on(uint8_t *p, uint8_t *mon)          /* the marker on mon at its stand-in point (no joint) */
{
    struct ms_state *s = ms_of(p);
    s->mk_mon = mon;
    s->mk_joint = 0xffff;
}
