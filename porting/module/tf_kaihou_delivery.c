/* W31 BEGIN: Kaihou 50/100/200 via Path A aux dispatch; 36 source-tick delay. */
#ifdef WP_TF_RYUKI_DELIVERY
#include "tf_kaihou_delivery.h"
#include "tf_ryuki_delivery.h"
#include "tf_enemy.h"
#include "ms.h"
#include "tf_engine.h"
#include "tf_combat.h"
static struct {
    unsigned state;
    unsigned target_hp;
    unsigned ticks_left;
    uint32_t mon;
    uint32_t hunter;
    uint32_t record;
    uint32_t bdd;
    uint32_t bdd_contact;
    uint32_t commit_seq;
    unsigned bucket;
    unsigned contact_hit;
    uint8_t area;
    uint8_t attack[512];
    unsigned attack_size;
    uint16_t armed_mv;
    unsigned armed_pred;
    unsigned armed_ok;
} kaihou;
static uint32_t kaihou_seq;
static void tail_fail(unsigned stage, uint32_t extra) {
#ifndef WP_TF_RYUKI_PRODUCTION
    volatile uint32_t *t = g_tf_ryuki_delivery_tail;
    unsigned a6d = kaihou.attack_size > 0x6du ? kaihou.attack[0x6d] : 0xffu;
    t[KAIHOU_TAIL_FAIL0] = ((uint32_t)stage << 24) | (a6d << 16) | (extra & 0xffffu);
    t[KAIHOU_TAIL_FAIL1] = kaihou.hunter;
#else
    (void)stage;
    (void)extra;
#endif
}
static void tail_kaihou(unsigned slot0, unsigned slot1) {
#ifndef WP_TF_RYUKI_PRODUCTION
    volatile uint32_t *t = g_tf_ryuki_delivery_tail;
    if (KAIHOU_TAIL_BASE + 7 >= 64)
        return;
    t[KAIHOU_TAIL_BASE] = (kaihou.state << 24) | (kaihou.target_hp & 0xffffffu);
    t[KAIHOU_TAIL_BASE + 1] = kaihou.mon;
    t[KAIHOU_TAIL_BASE + 2] = kaihou.bdd;
    t[KAIHOU_TAIL_BASE + 3] = slot0;
    t[KAIHOU_TAIL_BASE + 4] = slot1;
    t[KAIHOU_TAIL_BASE + 5] = kaihou.ticks_left | (kaihou.commit_seq << 16);
    t[KAIHOU_TAIL_BASE + 6] = kaihou.contact_hit | (kaihou.bucket << 16);
    t[KAIHOU_TAIL_BASE + 7] = (uint32_t)(uintptr_t)kaihou.attack;
#else
    (void)slot0;
    (void)slot1;
#endif
}
static int ptr_ok(uint32_t p) {
    if (!p || (p & 3u))
        return 0;
#ifdef MS_RECOMP
    return p >= 0x08000000u && p < 0xf0000000u;
#else
    return p >= MS_HEAP_POINTER_MIN && p < MS_HEAP_POINTER_END;
#endif
}
void tf_kaihou_delivery_init(void) {
    /* Includes the static attack clone and every borrowed native pointer. */
    for (unsigned i = 0; i < sizeof kaihou; i++)
        ((uint8_t *)&kaihou)[i] = 0;
    kaihou.area = 255u;
}
void tf_kaihou_delivery_cancel_mon(uint32_t mon) {
    if (kaihou.state == TF_KAIHOU_IDLE || kaihou.state == TF_KAIHOU_FIRED)
        return;
    if (kaihou.mon != mon)
        return;
    kaihou.state = TF_KAIHOU_CANCEL;
    tail_kaihou(0, 0);
    tf_kaihou_delivery_init();
}
void tf_kaihou_delivery_note_contact(struct tf_state *s, uint32_t mon, uint32_t attack, unsigned hit,
                                     unsigned bucket) {
    if (!s || bucket >= 2u || (hit != 91u && hit != 114u))
        return;
    if (!ptr_ok(attack) || !ptr_ok(mon))
        return;
    const uint8_t *src = (const uint8_t *)(uintptr_t)attack;
    unsigned n = sizeof kaihou.attack;
    for (unsigned i = 0; i < n; i++)
        kaihou.attack[i] = src[i];
    kaihou.attack_size = n;
    kaihou.attack[0x6d] = 1u;
    kaihou.hunter = (uint32_t)(uintptr_t)s->owner;
    FIELD(uint32_t, kaihou.attack, 0xc) = kaihou.hunter;
    FIELD(uint32_t, kaihou.attack, 0x70) = kaihou.hunter;
    uint32_t contact_bdd = FIELD(uint32_t, (void *)(uintptr_t)attack, 0xac);
    kaihou.bdd_contact = ptr_ok(contact_bdd) ? contact_bdd : 0;
    kaihou.bdd = tf_ryuki_delivery_stable_bdd(mon, kaihou.bdd_contact);
    kaihou.mon = mon;
    kaihou.bucket = bucket;
    kaihou.contact_hit = hit;
    kaihou.area = FIELD(uint8_t, s->owner, 0x1054);
    uint32_t rec = 0;
    if (ptr_ok(mon)) {
        uint8_t *m = (void *)(uintptr_t)mon;
        rec = FIELD(uint32_t, m, 0x9b8);
    }
    kaihou.record = rec;
    if (!ptr_ok(kaihou.bdd) || !kaihou.record)
        tail_fail(TF_KAIHOU_FAIL_BAD_CONTACT, kaihou.bdd & 0xffffu);
}
int tf_kaihou_delivery_schedule(struct tf_state *s, unsigned target_hp) {
    if (!s || !target_hp || kaihou.state == TF_KAIHOU_WAIT)
        return 0;
    if (!ptr_ok(kaihou.mon) || !kaihou.attack_size || !ptr_ok(kaihou.bdd))
        return 0;
    if (g_tf_combat.kaihou_last_boom_mv != 0xffffffffu)
        g_tf_combat.kaihou_last_boom_mv = target_hp;
    if (g_tf_combat.kaihou_booms_gated != 0xffffffffu)
        g_tf_combat.kaihou_booms_gated++;
    kaihou.target_hp = target_hp;
    kaihou.ticks_left = TF_KAIHOU_DELAY_TICKS;
    kaihou.commit_seq = ++kaihou_seq;
    kaihou.armed_ok = (unsigned)tf_ryuki_delivery_kaihou_arm(
        kaihou.mon, kaihou.bdd, target_hp, kaihou.hunter, kaihou.record, kaihou.attack, kaihou.attack_size,
        &kaihou.armed_mv, &kaihou.armed_pred);
    if (!kaihou.armed_ok) {
        tail_fail(TF_KAIHOU_FAIL_ARM_COEFF, kaihou.armed_mv);
        return 0;
    }
    kaihou.state = TF_KAIHOU_WAIT;
    tail_kaihou(kaihou.armed_mv, kaihou.armed_pred);
#ifndef WP_TF_RYUKI_PRODUCTION
    logf("tonfa-kaihou-delivery: arm hp=%u mv=%u pred=%u delay=%u mon=%x bdd=%x", target_hp, (unsigned)kaihou.armed_mv,
         kaihou.armed_pred, TF_KAIHOU_DELAY_TICKS, kaihou.mon, kaihou.bdd);
#endif
    return 1;
}
void tf_kaihou_delivery_tick(struct tf_state *s, uint32_t source_tick, uint8_t area) {
    if (kaihou.state != TF_KAIHOU_WAIT)
        return;
    if (area == 255u || kaihou.area != area) {
        kaihou.state = TF_KAIHOU_CANCEL;
        tail_fail(TF_KAIHOU_FAIL_TICK_AREA, area);
        tail_kaihou(0, 0xffu);
        tf_kaihou_delivery_init();
        return;
    }
    TfRyNativeSample live;
    if (!tf_enemy_sample(kaihou.mon, &live) || !live.alive || !ptr_ok(kaihou.mon) || !ptr_ok(kaihou.hunter)) {
        kaihou.state = TF_KAIHOU_CANCEL;
        tail_fail(TF_KAIHOU_FAIL_TICK_MON, live.alive);
        tail_kaihou(0, 0xfeu);
        tf_kaihou_delivery_init();
        return;
    }
    if (kaihou.ticks_left) {
        kaihou.ticks_left--;
        tail_kaihou(source_tick, kaihou.ticks_left);
        return;
    }
    uint32_t bdd = tf_ryuki_delivery_stable_bdd(kaihou.mon, kaihou.bdd_contact);
    if (ptr_ok(bdd))
        kaihou.bdd = bdd;
    unsigned dmg = 0;
    uint16_t mv = kaihou.armed_mv;
    int ok = tf_ryuki_delivery_kaihou_fire(kaihou.mon, kaihou.bdd, mv, &dmg);
    kaihou.state = TF_KAIHOU_FIRED;
    tail_kaihou((mv & 0xffffu) | (dmg << 16), ok ? 1u : 0u);
#ifndef WP_TF_RYUKI_PRODUCTION
    logf("tonfa-kaihou-delivery: fire mv=%u dmg=%u target=%u ok=%d bdd=%x", mv, dmg, kaihou.target_hp, ok, kaihou.bdd);
#endif
    tf_kaihou_delivery_init();
}
#endif /* WP_TF_RYUKI_DELIVERY */
/* W31 END */
