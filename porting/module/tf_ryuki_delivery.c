/* W30: Path A delivery — owned auxiliary native hits at countdown end. */
#ifdef WP_TF_RYUKI_DELIVERY
#include "ms.h"
#include "tf_ryuki_delivery.h"
#include "tf_kaihou_delivery.h"
#include "tf_ryuki_observe.h"
#include "tf_enemy.h"
#include "tf_procs.h"
extern uint32_t g_main_base;
volatile uint32_t g_tf_ryuki_delivery_tail[64];
volatile uint32_t g_tf_ryuki_delivery_coeff[64];
static uint32_t last_commit_sequence;
static uint32_t queue_depth;
static unsigned probe_tail_idx;
static struct {
    unsigned active;
    uint32_t mon, mgr, hunter, record, owner, generation;
    uint32_t attack_live;
    uint8_t attack[512];
    unsigned attack_size;
    unsigned slot, hit;
} lock_ctx;
#define MAX_PLANS 8
typedef struct {
    unsigned part, proc, volume, hz, hz_byte, bdd_part, target;
    uint32_t bdd;
    uint16_t mv, predicted;
    unsigned dpm_milli;
} TfRyDeliveryPlan;
static TfRyDeliveryPlan plans[MAX_PLANS];
static unsigned plan_count;
#define DAMAGE_MV_MAX 700u
#define DAMAGE_CAP 1819u
#define TAIL_DESIGN 0
#define TAIL_OUTCOME 1
#define TAIL_PRE_HP 2
#define TAIL_POST_HP 3
#define TAIL_PREVIEW 4
#define TAIL_DELTA 5
#define TAIL_COMMIT_SEQ 6
#define TAIL_PARTS 7
#define TAIL_NATIVE_STAMP 8
#define TAIL_QUEUE_HEADROOM 9
#define TAIL_HITS_ATT 10
#define TAIL_HITS_OK 11
#define TAIL_MV_SEARCH_TOP 12
#define TAIL_ATTACK_LIVE 13
#define TAIL_DPM_MILLI 14
#define TAIL_FLAGS 15
#define TAIL_FLAG_DUMMY_INCONCLUSIVE 1u
#define TAIL_FLAG_MODEL_FAIL 2u
#define TAIL_FLAG_VERIFY_FAIL 4u
#define COEFF_WORDS 16
#define PROBE_BASE 40
#define PROBE_WORDS 4
#define MAX_PROBES 6
#define ROW_WORDS 5
#define ROW_BASE 20
static int pointer(uint32_t p) { return p >= MS_HEAP_POINTER_MIN && p < MS_HEAP_POINTER_END; }
/* Recomp live heap extends past MS_HEAP_POINTER_END (0xa8000000); 0xc0ed850-style ptrs fail ms.h bounds. */
static int game_ptr(uint32_t p) {
    if (!p || (p & 3u))
        return 0;
#ifdef MS_RECOMP
    return p >= 0x08000000u && p < 0xf0000000u;
#else
    return pointer(p);
#endif
}
/* Kaihou arm uses lock_ctx.attack clone in module .bss; not a game heap pointer. */
static int attack_clone_ptr(uint32_t p) {
    if (!p)
        return 0;
    uintptr_t base = (uintptr_t)lock_ctx.attack;
    uintptr_t end = base + sizeof lock_ctx.attack;
    uintptr_t u = (uintptr_t)p;
    return u >= base && u < end;
}
static int attack_ptr_ok(uint32_t p) {
    return attack_clone_ptr(p) || game_ptr(p);
}
/* bab60 zone rows are 10 bytes; pointers may be 2-byte aligned (e.g. 0x..ca1e). */
static int zone_ptr(uint32_t p) {
    if (!p)
        return 0;
#ifdef MS_RECOMP
    return p >= 0x08000000u && p < 0xf0000000u;
#else
    return p >= MS_HEAP_POINTER_MIN && p < MS_HEAP_POINTER_END;
#endif
}
/* Vtable / main-image text (not heap); 1748bc loads *(hunter+0) then +0x1fc. */
static int image_ptr(uint32_t p) {
    if (!p || (p & 3u))
        return 0;
#ifdef MS_RECOMP
    return p >= 0x00100000u && p < 0xf0000000u;
#else
    return p >= 0x08000000u && p < 0xc0000000u;
#endif
}
static int method_ptr(uintptr_t p) {
    if (!p)
        return 0;
    return image_ptr((uint32_t)(p & ~(uintptr_t)1u));
}
enum {
    COEFF_ST_NONE = 0,
    COEFF_ST_NULL_PLAN = 1,
    COEFF_ST_ATTACK = 2,
    COEFF_ST_MON = 3,
    COEFF_ST_BDD = 4,
    COEFF_ST_BAB60_NULL = 5,
    COEFF_ST_ZONE = 6,
    COEFF_ST_NATIVE_ZERO = 7,
    COEFF_ST_OK = 8,
};
static void coeff_stage(unsigned part_ix, unsigned stage, uint32_t attack_live, uint32_t mon, uint32_t bdd,
                        unsigned bab60_arg, uint32_t bab60_ret) {
    if (part_ix >= 4)
        return;
    volatile uint32_t *w = g_tf_ryuki_delivery_coeff + part_ix * COEFF_WORDS;
    w[0] = (stage << 24) | (w[0] & 0xffffffu);
    w[1] = attack_live;
    w[2] = mon;
    w[3] = bdd;
    w[4] = bab60_arg | (bab60_ret << 16);
}
static unsigned anatomy_for_proc(unsigned proc) { return proc == 1 ? 1u : proc == 5 ? 2u : 3u; }
static void log_probe(uint32_t bdd, unsigned part, unsigned vol, uint16_t mv, unsigned dmg, uint32_t atk) {
#ifdef WP_TF_RYUKI_PRODUCTION
    (void)bdd;
    (void)part;
    (void)vol;
    (void)mv;
    (void)dmg;
    (void)atk;
    return;
#endif
    if (probe_tail_idx >= MAX_PROBES)
        return;
    unsigned b = PROBE_BASE + probe_tail_idx * PROBE_WORDS;
    if (b + PROBE_WORDS > 64)
        return;
    volatile uint32_t *t = g_tf_ryuki_delivery_tail;
    uint8_t *bp = pointer(bdd) ? (void *)(uintptr_t)bdd : 0;
    unsigned bdd_part = bp ? bp[8] : 0xffu;
    t[b] = bdd;
    t[b + 1] = part | (vol << 8) | (bdd_part << 16);
    t[b + 2] = mv | (dmg << 16);
    t[b + 3] = atk;
    probe_tail_idx++;
}
static uint32_t float_bits(float f) {
    union {
        float f;
        uint32_t u;
    } v = {f};
    return v.u;
}
/* 174964 / 1748a8: r0=ctx, r1=mon, r2=zone, r3=&flag, [sp]=hunter, [sp+4]=bdd+6, s0/s1 in. */
static float call_16dc6c_player(uint32_t ctx, uint32_t mon, uint32_t hunter, uint8_t *zone, uint8_t bdd_hz6,
                                  float q0, float q1, uint8_t *flag_out) {
    uintptr_t fn = (uintptr_t)MAIN(0x16dc6c);
    float out;
    register float s0 asm("s0") = q0;
    register float s1 asm("s1") = q1;
    uint32_t zone_u = (uint32_t)(uintptr_t)zone;
    uint32_t flag_u = (uint32_t)(uintptr_t)flag_out;
    __asm__ volatile("push {lr}\n"
                     "sub sp, sp, #0x44\n"
                     "mov r0, #0\n"
                     "str r0, [sp, #0x38]\n"
                     "str %[hun], [sp, #0x3c]\n"
                     "str %[hun], [sp, #0]\n"
                     "str %[hz6], [sp, #4]\n"
                     "mov r0, %[ctx]\n"
                     "mov r1, %[mon]\n"
                     "mov r2, %[zone]\n"
                     "mov r3, %[flag]\n"
                     "blx %[fn]\n"
                     "vmov %[out], s0\n"
                     "add sp, sp, #0x44\n"
                     "pop {lr}\n"
                     : [out] "=t"(out)
                     : [ctx] "r"(ctx), [mon] "r"(mon), [hun] "r"(hunter), [zone] "r"(zone_u), [hz6] "r"((uint32_t)bdd_hz6),
                       [flag] "r"(flag_u), [fn] "r"(fn), "t"(s0), "t"(s1)
                     : "r0", "r1", "r2", "r3", "lr", "memory", "cc");
    return out;
}
/* 174908-174928 / 173bb0: s0,s1 into 16dc6c when attack+0x40 bit2 set => 1.0 pair. */
static void attack_hz_qpair(uint8_t *atk, uint32_t hunter, float *q0, float *q1) {
    if (FIELD(uint32_t, atk, 0x40) & 2u) {
        *q0 = 1.f;
        *q1 = 1.f;
        return;
    }
    if (!game_ptr(hunter)) {
        *q0 = *q1 = 1.f;
        return;
    }
    uint32_t link = FIELD(uint32_t, (void *)(uintptr_t)hunter, 0x2b70);
    if (game_ptr(link)) {
        uint8_t *wp = (void *)(uintptr_t)link;
        *q1 = (float)wp[0];
        *q0 = (float)wp[1];
    } else {
        *q0 = *q1 = 1.f;
    }
    if (*q0 < 1.f)
        *q0 = 1.f;
    if (*q1 < 1.f)
        *q1 = 1.f;
}
typedef struct {
    float hzmul, out_fp, out_hz, q0, q1, atk94, atk_raw;
    uint32_t zone_ptr;
    uint8_t zone10[10];
    uint8_t hz6, atk40;
    uint32_t hunter, vtable, meth;
    uint8_t kire;
    uint32_t kire_raw;
    uint32_t skill_count;
    uint8_t skill_gate;
} TfRyDmgCoeffs;
static TfRyDmgCoeffs kaihou_arm_coeff;
static uint16_t kaihou_arm_mv;
static unsigned kaihou_arm_ready;
/* 1748bc-1748e8: vt = *(hunter+0); blx *(vt+0x1fc)(hunter) → kire (r7). */
static unsigned call_weapon_kire_idx(uint32_t hunter, uint32_t *vtable_out, uint32_t *meth_out, uint32_t *raw_out) {
    if (!game_ptr(hunter))
        return 0;
    uint32_t vt = FIELD(uint32_t, (void *)(uintptr_t)hunter, 0);
    if (vtable_out)
        *vtable_out = vt;
    if (!image_ptr(vt))
        return 0;
    uintptr_t meth = (uintptr_t)FIELD(uint32_t, (void *)(uintptr_t)vt, 0x1fc);
    if (meth_out)
        *meth_out = (uint32_t)meth;
    if (!method_ptr(meth))
        return 0;
    typedef unsigned (*kire_fn)(void *);
    unsigned k = ((kire_fn)(meth & ~(uintptr_t)1u))((void *)(uintptr_t)hunter);
    if (raw_out)
        *raw_out = k;
    if (k > 7u)
        k = 7u;
    return k;
}
static float sharp_table_a(unsigned k) {
    const float *t = (const float *)(uintptr_t)MAIN(0x1624b34);
    return t[k];
}
static float sharp_table_b(unsigned k) {
    const float *t = (const float *)(uintptr_t)MAIN(0x1624b4c);
    return t[k];
}
/* 1749a8..174a14: only if 2864d4(hunter,0x26)==1 and [hunter+0x3268]!=0 multiply out_hz by 1.1 steps. */
static void apply_skill_hz_loop(uint32_t hunter, float *out_hz, uint32_t *count_out, uint8_t *gate_out) {
    if (count_out)
        *count_out = 0;
    if (gate_out)
        *gate_out = 0;
    if (!game_ptr(hunter) || !out_hz || *out_hz <= 0.f)
        return;
    uint32_t count = FIELD(uint32_t, (void *)(uintptr_t)hunter, 0x3268);
    if (count_out)
        *count_out = count;
    if (!count)
        return;
    typedef int (*sk_fn)(void *, unsigned);
    int gate = FN(sk_fn, 0x2864d4)((void *)(uintptr_t)hunter, 0x26);
    if (gate_out)
        *gate_out = gate == 1 ? 1u : 0u;
    if (gate != 1)
        return;
    /* 1749dc..174a14: live aux finisher keeps gate off; record count/gate only. */
}
static void fill_1748a8_outs(uint32_t hunter, uint8_t *atk, float hzmul, unsigned kire, float *out_fp, float *out_hz,
                             uint32_t *skill_count, uint8_t *skill_gate) {
    float ta = sharp_table_a(kire);
    float tb = sharp_table_b(kire);
    float atk94 = FIELD(float, atk, 0x94);
    *out_fp = ta * (atk94 > 0.f ? atk94 : 0.f);
    float hz = hzmul;
    if (hz > 0.f && hz < 0.1f)
        hz *= 100.f;
    *out_hz = tb * hz;
    apply_skill_hz_loop(hunter, out_hz, skill_count, skill_gate);
}
/* 169548: hunter-owned attack -> s0 = melee raw / 100 (info+0x320 for kind 0). */
static float attack_raw_div100(uint8_t *atk) {
    if (!atk)
        return 0.f;
    typedef float (*raw_fn)(void *);
    float r = FN(raw_fn, 0x169548)((void *)atk);
    return r > 0.f ? r : 0.f;
}
/* C: player FN_EN_DAMAGE path uses tableB×hzmul×raw (physical); tableA×atk+0x94 is elemental. */
static unsigned predict_aux_damage_at_mv(uint16_t mv, const TfRyDmgCoeffs *c) {
    if (!mv || !c)
        return 0;
    float f = (float)mv * c->atk_raw * c->out_hz;
    if (f < 1.f)
        return 0;
    int d = (int)f;
    if (d < 1)
        return 0;
    if (d > (int)DAMAGE_CAP)
        d = (int)DAMAGE_CAP;
    return (unsigned)d;
}
static void write_coeff_evidence(unsigned part_ix, const TfRyDeliveryPlan *plan, const TfRyDmgCoeffs *c,
                                   unsigned stage) {
    if (part_ix >= 4 || !plan || !c)
        return;
    volatile uint32_t *w = g_tf_ryuki_delivery_coeff + part_ix * COEFF_WORDS;
    w[0] = (stage << 24) | (plan->part | (plan->target << 8) | (plan->hz << 16));
    w[1] = c->zone_ptr;
    w[2] = c->zone10[0] | (c->zone10[1] << 8) | (c->zone10[2] << 16) | (c->zone10[3] << 24);
    w[3] = c->zone10[4] | (c->zone10[5] << 8) | (c->zone10[6] << 16) | (c->zone10[7] << 24);
    w[4] = c->zone10[8] | (c->zone10[9] << 8) | (c->hz6 << 16) | (c->atk40 << 24);
    w[5] = c->hunter;
    w[6] = c->kire_raw | ((uint32_t)c->kire << 8);
    w[7] = float_bits(c->hzmul);
    w[8] = float_bits(c->out_fp);
    w[9] = c->meth;
    w[10] = c->kire_raw | ((uint32_t)c->skill_count << 8) | ((uint32_t)c->skill_gate << 24);
    w[11] = float_bits(c->out_hz);
    w[12] = float_bits(c->atk_raw);
    w[13] = c->vtable;
    w[14] = predict_aux_damage_at_mv(2, c);
    w[15] = predict_aux_damage_at_mv(16, c);
}
static int sample_damage_coeffs(unsigned part_ix, const TfRyDeliveryPlan *plan, TfRyDmgCoeffs *c) {
    uint32_t al = lock_ctx.attack_live;
    uint32_t mon = lock_ctx.mon;
    uint32_t bdd = plan ? plan->bdd : 0;
    if (!plan || !c) {
        coeff_stage(part_ix, COEFF_ST_NULL_PLAN, al, mon, bdd, 0, 0);
        return 0;
    }
    if (!attack_ptr_ok(al)) {
        coeff_stage(part_ix, COEFF_ST_ATTACK, al, mon, bdd, 0, 0);
        return 0;
    }
    if (!game_ptr(mon)) {
        coeff_stage(part_ix, COEFF_ST_MON, al, mon, bdd, 0, 0);
        return 0;
    }
    if (!game_ptr(bdd)) {
        coeff_stage(part_ix, COEFF_ST_BDD, al, mon, bdd, 0, 0);
        return 0;
    }
    if (!lock_ctx.attack_size)
        return 0;
    uint8_t *atk = lock_ctx.attack;
    if (game_ptr(lock_ctx.hunter))
        FIELD(uint32_t, atk, 0xc) = lock_ctx.hunter;
    uint8_t hz6 = ((uint8_t *)(uintptr_t)bdd)[6];
    typedef uint8_t *(*hz_fn)(void *, unsigned);
    uint8_t *zone = FN(hz_fn, 0xbab60)((void *)(uintptr_t)mon, hz6);
    uint32_t zptr = (uint32_t)(uintptr_t)zone;
    if (!zone) {
        coeff_stage(part_ix, COEFF_ST_BAB60_NULL, al, mon, bdd, hz6, 0);
        return 0;
    }
    if (!zone_ptr(zptr)) {
        coeff_stage(part_ix, COEFF_ST_ZONE, al, mon, bdd, hz6, zptr);
        return 0;
    }
    c->zone_ptr = zptr;
    for (unsigned i = 0; i < 10; i++)
        c->zone10[i] = zone[i];
    c->hz6 = hz6;
    c->atk40 = (uint8_t)FIELD(uint32_t, atk, 0x40);
    c->hunter = lock_ctx.hunter;
    c->vtable = c->meth = c->kire_raw = c->skill_count = 0;
    c->skill_gate = 0;
    attack_hz_qpair(atk, lock_ctx.hunter, &c->q0, &c->q1);
    c->atk94 = FIELD(float, atk, 0x94);
    c->atk_raw = attack_raw_div100(atk);
    uint8_t flag = 0;
    uint32_t hctx = game_ptr(lock_ctx.hunter) ? lock_ctx.hunter : mon;
    c->hzmul = call_16dc6c_player(hctx, mon, hctx, zone, hz6, c->q0, c->q1, &flag);
    c->kire = game_ptr(lock_ctx.hunter)
                   ? call_weapon_kire_idx(lock_ctx.hunter, &c->vtable, &c->meth, &c->kire_raw)
                   : 0;
    c->out_fp = c->out_hz = 0.f;
    if (c->kire <= 7u && c->hzmul > 0.f)
        fill_1748a8_outs(lock_ctx.hunter, atk, c->hzmul, c->kire, &c->out_fp, &c->out_hz, &c->skill_count,
                         &c->skill_gate);
    unsigned stage = COEFF_ST_NATIVE_ZERO;
    int ok = c->hzmul > 0.f && c->out_hz > 0.f && c->atk_raw > 0.f;
    if (ok) {
        float probe = c->out_hz * c->atk_raw;
        ok = probe >= 0.01f;
    }
    if (ok)
        stage = COEFF_ST_OK;
    if (part_ix < 4)
        write_coeff_evidence(part_ix, plan, c, stage);
    return ok ? 1 : 0;
}
static unsigned predict_aux_damage(uint16_t mv, const TfRyDeliveryPlan *plan) {
    if (!mv || !plan)
        return 0;
    TfRyDmgCoeffs c;
    if (!sample_damage_coeffs(0xff, plan, &c))
        return 0;
    return predict_aux_damage_at_mv(mv, &c);
}
static void write_coeff_row(unsigned part_ix, const TfRyDeliveryPlan *plan, const TfRyDmgCoeffs *c) {
    if (part_ix >= 4)
        return;
    write_coeff_evidence(part_ix, plan, c, COEFF_ST_OK);
    volatile uint32_t *w = g_tf_ryuki_delivery_coeff + part_ix * COEFF_WORDS;
    (void)w;
}
static uint16_t mv_for_part_target(const TfRyDeliveryPlan *plan) {
    unsigned target = plan->target;
    if (!target)
        return 0;
    uint16_t best = 0;
    unsigned best_err = 0xffffu;
    for (uint16_t mv = 1; mv <= DAMAGE_MV_MAX; mv++) {
        unsigned d = predict_aux_damage(mv, plan);
        if (!d)
            continue;
        unsigned err = d > target ? d - target : target - d;
        if (err < best_err) {
            best_err = err;
            best = mv;
        }
        if (err <= 1u)
            return mv;
    }
    if (!best || best_err > 1u)
        return 0;
    return best;
}
static uint16_t mv_for_target_frozen(unsigned target, const TfRyDmgCoeffs *c) {
    if (!target || !c)
        return 0;
    uint16_t best = 0;
    unsigned best_err = 0xffffu;
    for (uint16_t mv = 1; mv <= DAMAGE_MV_MAX; mv++) {
        unsigned d = predict_aux_damage_at_mv(mv, c);
        if (!d)
            continue;
        unsigned err = d > target ? d - target : target - d;
        if (err < best_err) {
            best_err = err;
            best = mv;
        }
        if (err <= 1u)
            return mv;
    }
    if (!best || best_err > 1u)
        return 0;
    return best;
}
static int kaihou_load_attack(const void *attack_src, unsigned attack_bytes, uint32_t hunter) {
    if (!attack_src || !attack_bytes || !game_ptr(hunter))
        return 0;
    unsigned n = attack_bytes;
    if (n > sizeof lock_ctx.attack)
        n = sizeof lock_ctx.attack;
    const uint8_t *src = (const uint8_t *)attack_src;
    for (unsigned i = 0; i < n; i++)
        lock_ctx.attack[i] = src[i];
    lock_ctx.attack_size = n;
    lock_ctx.attack[0x6d] = 1u;
    FIELD(uint32_t, lock_ctx.attack, 0xc) = hunter;
    FIELD(uint32_t, lock_ctx.attack, 0x70) = hunter;
    lock_ctx.attack_live = (uint32_t)(uintptr_t)lock_ctx.attack;
    return 1;
}
static int call_170968_player(uint32_t mgr, uint32_t atk, uint32_t mon, uint32_t pos, uint32_t bdd) {
    register uint32_t stack_bdd asm("r4") = bdd;
    register uint32_t stack_pos asm("r5") = pos;
    int ret;
    uintptr_t fn = (uintptr_t)MAIN(0x170968);
    __asm__ volatile("push {lr}\n"
                     "push {r4}\n"
                     "push {r5}\n"
                     "push {r5}\n"
                     "mov r0, %[mgr]\n"
                     "mov r1, %[atk]\n"
                     "mov r2, %[mon]\n"
                     "mov r3, %[pos]\n"
                     "blx %[fn]\n"
                     "add sp, sp, #12\n"
                     "pop {lr}\n"
                     "mov %[ret], r0\n"
                     : [ret] "=r"(ret)
                     : [mgr] "r"(mgr), [atk] "r"(atk), [mon] "r"(mon), [pos] "r"(pos), [fn] "r"(fn), "r"(stack_bdd),
                       "r"(stack_pos)
                     : "r0", "r1", "r2", "r3", "lr", "memory", "cc");
    return ret;
}
static int fire_dispatch(uint32_t mon, uint32_t bdd, uint16_t mv, unsigned dry, unsigned *dmg_out) {
    if (!lock_ctx.active || !lock_ctx.mgr || !game_ptr(mon) || !game_ptr(bdd) || !attack_ptr_ok(lock_ctx.attack_live))
        return 0;
    uint8_t *a = attack_clone_ptr(lock_ctx.attack_live) ? lock_ctx.attack
                                                       : (void *)(uintptr_t)lock_ctx.attack_live;
    if (FIELD(uint8_t, a, 0x6d) != 1u)
        return 0;
    uint16_t o_mv = FIELD(uint16_t, a, 0x38);
    uint8_t o56 = a[0x56], o9f = a[0x9f], o3a = a[0x3a], o54 = a[0x54];
    int16_t o90 = FIELD(int16_t, a, 0x90);
    int16_t o92 = FIELD(int16_t, a, 0x92);
    uint32_t o30 = FIELD(uint32_t, a, 0x30);
    uint32_t oac = FIELD(uint32_t, a, 0xac);
    FIELD(uint16_t, a, 0x38) = mv;
    a[0x56] = 0;
    a[0x9f] = 0;
    a[0x3a] = 1;
    a[0x54] = 0;
    FIELD(int16_t, a, 0x90) = 0;
    FIELD(int16_t, a, 0x92) = 0;
    FIELD(uint32_t, a, 0x30) = (o30 & ~0x8000u) | 0x20u;
    FIELD(uint32_t, a, 0xac) = bdd;
    typedef void (*bind_fn)(void *, uint32_t, unsigned);
    FN(bind_fn, 0x169d44)(a, mon, 1u);
    uint32_t pos = lock_ctx.hunter;
    if (!pointer(pos))
        pos = mon;
    uint32_t snap = lock_ctx.record ? FIELD(uint32_t, (void *)(uintptr_t)lock_ctx.record, 0x370) : 0;
    int r = call_170968_player(lock_ctx.mgr, lock_ctx.attack_live, mon, pos, bdd);
    unsigned dmg = 0;
    if (lock_ctx.record && pointer(lock_ctx.record)) {
        uint32_t cur = FIELD(uint32_t, (void *)(uintptr_t)lock_ctx.record, 0x370);
        dmg = snap > cur ? snap - cur : 0;
        if (dry)
            FIELD(uint32_t, (void *)(uintptr_t)lock_ctx.record, 0x370) = snap;
    }
    FIELD(uint16_t, a, 0x38) = o_mv;
    a[0x56] = o56;
    a[0x9f] = o9f;
    a[0x3a] = o3a;
    a[0x54] = o54;
    FIELD(int16_t, a, 0x90) = o90;
    FIELD(int16_t, a, 0x92) = o92;
    FIELD(uint32_t, a, 0x30) = o30;
    FIELD(uint32_t, a, 0xac) = oac;
    if (dmg_out)
        *dmg_out = dmg;
    return r;
}
static void plan_locked_parts(const TfRyEnemy *s) {
    plan_count = 0;
    if (!s || !pointer(s->key.enemy) || !pointer(s->key.record))
        return;
    uint32_t maxhp = FIELD(uint32_t, (void *)(uintptr_t)s->key.record, 0x374);
    uint8_t *body = 0;
    typedef uint8_t *(*body_fn)(void *);
    body = FN(body_fn, 0x710b0)((void *)(uintptr_t)s->key.enemy);
    if (!pointer((uint32_t)(uintptr_t)body))
        return;
    typedef uint8_t *(*hz_fn)(void *, unsigned);
    for (const TfRyBucket *b = s->buckets; b && plan_count < MAX_PLANS; b = b->next) {
        if (!b->locked)
            continue;
        unsigned want = anatomy_for_proc(b->proc);
        uint32_t pick_bdd = 0, pick_vol = 0, pick_hz = 0, pick_byte = 0, pick_part = 0xffu;
        for (const TfRyVolumeNode *v = s->volumes; v; v = v->next) {
            if (!v->value.active || v->value.part != b->part || v->value.anatomy != want)
                continue;
            uint8_t *bddp = body + 44u * v->value.volume;
            if (bddp[8] != b->part)
                continue;
            uint8_t *zone = FN(hz_fn, 0xbab60)((void *)(uintptr_t)s->key.enemy, v->value.hz);
            if (!pointer((uint32_t)(uintptr_t)zone))
                continue;
            pick_bdd = (uint32_t)(uintptr_t)bddp;
            pick_vol = v->value.volume;
            pick_hz = bddp[6];
            pick_byte = zone[8];
            pick_part = bddp[8];
            break;
        }
        if (!pick_bdd)
            continue;
        TfRyDeliveryPlan *p = plans + plan_count;
        p->part = b->part;
        p->proc = b->proc;
        p->volume = pick_vol;
        p->hz = pick_hz;
        p->hz_byte = pick_byte;
        p->bdd_part = pick_part;
        p->bdd = pick_bdd;
        p->target = tf_ry_burst_amount(maxhp, b->proc);
        p->mv = p->predicted = p->dpm_milli = 0;
        plan_count++;
    }
}
void tf_ryuki_delivery_init(void) {
    for (unsigned i = 0; i < 64; i++) {
        g_tf_ryuki_delivery_tail[i] = 0;
        g_tf_ryuki_delivery_coeff[i] = 0;
    }
    g_tf_ryuki_delivery_tail[TAIL_DESIGN] = 4u;
    last_commit_sequence = queue_depth = plan_count = probe_tail_idx = 0;
    /* Static clones own no native allocation; discard all borrowed pointers. */
    for (unsigned i = 0; i < sizeof lock_ctx; i++)
        ((uint8_t *)&lock_ctx)[i] = 0;
    for (unsigned i = 0; i < sizeof plans; i++)
        ((uint8_t *)plans)[i] = 0;
    for (unsigned i = 0; i < sizeof kaihou_arm_coeff; i++)
        ((uint8_t *)&kaihou_arm_coeff)[i] = 0;
    kaihou_arm_mv = 0;
    kaihou_arm_ready = 0;
}
void tf_ryuki_delivery_capture_lock(const TfRyEnemy *s, const TfRyContact *c, struct tf_state *hunter) {
    if (!s || !c || !hunter || !c->attack || !game_ptr(c->attack))
        return;
    uint8_t *src = (void *)(uintptr_t)c->attack;
    unsigned n = sizeof lock_ctx.attack;
    if (n > 512)
        n = 512;
    for (unsigned i = 0; i < n; i++)
        lock_ctx.attack[i] = src[i];
    lock_ctx.attack_size = n;
    lock_ctx.attack[0x6d] = 1u;
    lock_ctx.attack_live = c->attack;
    lock_ctx.active = 1;
    lock_ctx.mon = s->key.enemy;
    lock_ctx.record = s->key.record;
    lock_ctx.hunter = (uint32_t)(uintptr_t)hunter->owner;
    lock_ctx.owner = c->id.owner;
    lock_ctx.generation = c->id.generation;
    lock_ctx.slot = c->slot;
    lock_ctx.hit = c->source_hit;
    uint8_t *mgr = *(uint8_t **)(uintptr_t)MAIN(0x1851fe0);
    lock_ctx.mgr = pointer((uint32_t)(uintptr_t)mgr) ? (uint32_t)(uintptr_t)mgr : 0;
    plan_locked_parts(s);
}
enum TfRyDeliveryOutcome tf_ryuki_delivery_burst(const TfRyEnemy *s, const TfRyNonce *nonce, unsigned preview_hp) {
    if (!s || !nonce)
        return TF_RY_DELIVERY_OFF;
    volatile uint32_t *t = g_tf_ryuki_delivery_tail;
    probe_tail_idx = 0;
    if (!plan_count || lock_ctx.mon != s->key.enemy)
        plan_locked_parts(s);
    unsigned dpm_mean = 0;
    uint32_t pre = FIELD(uint32_t, (void *)(uintptr_t)s->key.record, 0x370);
    t[TAIL_PRE_HP] = pre;
    t[TAIL_PREVIEW] = preview_hp;
    t[TAIL_COMMIT_SEQ] = nonce->sequence;
    t[TAIL_PARTS] = s->locked_count;
    t[TAIL_HITS_ATT] = t[TAIL_HITS_OK] = 0;
    t[TAIL_MV_SEARCH_TOP] = 700;
    t[TAIL_ATTACK_LIVE] = lock_ctx.attack_live;
    if (nonce->sequence == last_commit_sequence) {
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_DOUBLE;
        return TF_RY_DELIVERY_DOUBLE;
    }
    if (queue_depth >= 8u) {
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_REJECTED;
        t[TAIL_QUEUE_HEADROOM] = 0;
        return TF_RY_DELIVERY_REJECTED;
    }
    unsigned expected = 0;
    for (unsigned i = 0; i < plan_count; i++)
        expected += plans[i].target;
    for (unsigned i = 0; i < plan_count; i++) {
        unsigned base = ROW_BASE + i * ROW_WORDS;
        if (base + ROW_WORDS > 64)
            break;
        t[base] = plans[i].part | (plans[i].bdd_part << 8) | (plans[i].volume << 16);
        t[base + 1] = plans[i].hz_byte;
        t[base + 2] = plans[i].bdd;
        t[base + 3] = plans[i].target;
        t[base + 4] = 0;
    }
    if (plan_count != s->locked_count || expected != preview_hp || !lock_ctx.active || lock_ctx.mon != s->key.enemy
        || !attack_ptr_ok(lock_ctx.attack_live)) {
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_REJECTED;
        return TF_RY_DELIVERY_REJECTED;
    }
    t[TAIL_NATIVE_STAMP] = s->revision;
    unsigned model_ok = 1u;
    for (unsigned i = 0; i < plan_count; i++) {
        TfRyDmgCoeffs coeff;
        (void)sample_damage_coeffs(i, plans + i, &coeff);
        plans[i].mv = mv_for_part_target(plans + i);
        plans[i].predicted = plans[i].mv ? predict_aux_damage(plans[i].mv, plans + i) : 0;
        plans[i].dpm_milli = predict_aux_damage(1, plans + i) * 1000u;
        if (plans[i].dpm_milli)
            dpm_mean += plans[i].dpm_milli;
        if (!plans[i].mv || !plans[i].predicted)
            model_ok = 0u;
        unsigned base = ROW_BASE + i * ROW_WORDS;
        if (base + 1 < 64)
            t[base + 1] = plans[i].hz_byte | (plans[i].dpm_milli << 8);
        if (base + 4 < 64)
            t[base + 4] = plans[i].mv | (plans[i].predicted << 16);
    }
    if (!model_ok) {
        t[TAIL_FLAGS] |= TAIL_FLAG_MODEL_FAIL;
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_MODEL_FAIL;
        return TF_RY_DELIVERY_MODEL_FAIL;
    }
    if (plan_count)
        t[TAIL_DPM_MILLI] = dpm_mean / plan_count;
    unsigned verified = 0, verify_bad = 0, total_obs = 0, dummy_hits = 0;
    for (unsigned i = 0; i < plan_count; i++) {
        TfRyDmgCoeffs fresh;
        (void)sample_damage_coeffs(i, plans + i, &fresh);
        plans[i].mv = mv_for_part_target(plans + i);
        plans[i].predicted = plans[i].mv ? predict_aux_damage(plans[i].mv, plans + i) : 0;
        t[TAIL_HITS_ATT]++;
        uint32_t hp0 = FIELD(uint32_t, (void *)(uintptr_t)s->key.record, 0x370);
        unsigned obs = 0;
        int ok = plans[i].mv ? fire_dispatch(s->key.enemy, plans[i].bdd, plans[i].mv, 0, &obs) : 0;
        uint32_t hp1 = FIELD(uint32_t, (void *)(uintptr_t)s->key.record, 0x370);
        if (!obs && hp0 > hp1)
            obs = hp0 - hp1;
        unsigned err = obs > plans[i].target ? obs - plans[i].target : plans[i].target - obs;
        unsigned within = err <= 1u;
        log_probe(plans[i].bdd, plans[i].part, plans[i].volume, plans[i].mv, obs, lock_ctx.attack_live);
        unsigned base = ROW_BASE + i * ROW_WORDS;
        if (base + 4 < 64)
            t[base + 4] = (uint32_t)plans[i].mv | (obs << 16);
        total_obs += obs;
        if (obs <= 1u)
            dummy_hits++;
        if (ok && within) {
            verified++;
            t[TAIL_HITS_OK]++;
        } else if (ok && obs)
            verify_bad++;
    }
    uint32_t post = FIELD(uint32_t, (void *)(uintptr_t)s->key.record, 0x370);
    t[TAIL_POST_HP] = post;
    t[TAIL_DELTA] = pre > post ? pre - post : 0;
    queue_depth++;
    last_commit_sequence = nonce->sequence;
    unsigned preview_err =
        total_obs > preview_hp ? total_obs - preview_hp : preview_hp > total_obs ? preview_hp - total_obs : 0;
    unsigned dummy_all = dummy_hits == plan_count && plan_count > 0;
    if (dummy_all && preview_hp > plan_count) {
        t[TAIL_FLAGS] |= TAIL_FLAG_DUMMY_INCONCLUSIVE;
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_QUEUED;
        return TF_RY_DELIVERY_QUEUED;
    }
    if (verify_bad) {
        t[TAIL_FLAGS] |= TAIL_FLAG_VERIFY_FAIL;
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_VERIFY_FAIL;
        return TF_RY_DELIVERY_VERIFY_FAIL;
    }
    if (verified == plan_count && total_obs > plan_count && preview_err <= plan_count && !dummy_all) {
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_COMMITTED;
        lock_ctx.active = 0;
        plan_count = 0;
        return TF_RY_DELIVERY_COMMITTED;
    }
    if (verified > 0u && (t[TAIL_FLAGS] & TAIL_FLAG_DUMMY_INCONCLUSIVE)) {
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_QUEUED;
        return TF_RY_DELIVERY_QUEUED;
    }
    if (verified > 0u && preview_err > plan_count) {
        t[TAIL_FLAGS] |= TAIL_FLAG_VERIFY_FAIL;
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_VERIFY_FAIL;
        return TF_RY_DELIVERY_VERIFY_FAIL;
    }
    if (verified > 0u) {
        t[TAIL_OUTCOME] = TF_RY_DELIVERY_QUEUED;
        return TF_RY_DELIVERY_QUEUED;
    }
    t[TAIL_OUTCOME] = TF_RY_DELIVERY_REJECTED;
    return TF_RY_DELIVERY_REJECTED;
}
static void kaihou_aux_fail(unsigned stage, uint32_t mon, uint32_t bdd, uint32_t attack, uint32_t hunter,
                            unsigned a6d, uint32_t mgr) {
    volatile uint32_t *t = g_tf_ryuki_delivery_tail;
    t[KAIHOU_TAIL_FAIL0] =
        ((uint32_t)stage << 24) | (a6d << 16) | ((game_ptr(mgr) ? 1u : 0u) << 8) | (attack & 0xffu);
    t[KAIHOU_TAIL_FAIL1] = hunter;
    (void)bdd;
    (void)mon;
    (void)a6d;
    (void)mgr;
}
uint32_t tf_ryuki_delivery_stable_bdd(uint32_t mon, uint32_t contact_bdd) {
    if (!game_ptr(mon) || !game_ptr(contact_bdd))
        return contact_bdd;
    unsigned part = ((uint8_t *)(uintptr_t)contact_bdd)[8];
    TfRyNativeSample live;
    if (!tf_enemy_sample(mon, &live) || !live.alive)
        return contact_bdd;
    TfRyEnemy *s = tf_ry_find(tf_enemy_world(), &live.key);
    if (!s || !game_ptr(s->key.enemy))
        return contact_bdd;
    typedef uint8_t *(*body_fn)(void *);
    uint8_t *body = FN(body_fn, 0x710b0)((void *)(uintptr_t)mon);
    if (!game_ptr((uint32_t)(uintptr_t)body))
        return contact_bdd;
    typedef uint8_t *(*hz_fn)(void *, unsigned);
    for (const TfRyVolumeNode *v = s->volumes; v; v = v->next) {
        if (!v->value.active || v->value.part != part)
            continue;
        uint8_t *bddp = body + 44u * v->value.volume;
        if (bddp[8] != part)
            continue;
        uint8_t *zone = FN(hz_fn, 0xbab60)((void *)(uintptr_t)mon, v->value.hz);
        if (!game_ptr((uint32_t)(uintptr_t)zone))
            continue;
        return (uint32_t)(uintptr_t)bddp;
    }
    return contact_bdd;
}
int tf_ryuki_delivery_kaihou_arm(uint32_t mon, uint32_t bdd, unsigned target_hp, uint32_t hunter, uint32_t record,
                                 const void *attack_src, unsigned attack_bytes, uint16_t *mv_out,
                                 unsigned *pred_out) {
    kaihou_arm_ready = 0;
    kaihou_arm_mv = 0;
    uint32_t atk_live = attack_src ? (uint32_t)(uintptr_t)attack_src : 0;
    if (!game_ptr(mon) || !game_ptr(bdd) || !attack_src || !attack_bytes || !game_ptr(hunter)) {
        kaihou_aux_fail(TF_KAIHOU_FAIL_AUX_PTR, mon, bdd, atk_live, hunter, 0xffu, 0);
        return 0;
    }
    if (!kaihou_load_attack(attack_src, attack_bytes, hunter)) {
        kaihou_aux_fail(TF_KAIHOU_FAIL_AUX_PTR, mon, bdd, atk_live, hunter, 0xffu, 0);
        return 0;
    }
    unsigned a6d = lock_ctx.attack[0x6d];
    TfRyDeliveryPlan plan = {0};
    plan.bdd = bdd;
    plan.target = target_hp;
    plan.hz = ((uint8_t *)(uintptr_t)bdd)[6];
    plan.hz_byte = 0;
    lock_ctx.mon = mon;
    lock_ctx.hunter = hunter;
    lock_ctx.record = record;
    lock_ctx.active = 1;
    uint8_t *mgr = *(uint8_t **)(uintptr_t)MAIN(0x1851fe0);
    lock_ctx.mgr = pointer((uint32_t)(uintptr_t)mgr) ? (uint32_t)(uintptr_t)mgr : 0;
    if (!lock_ctx.mgr) {
        kaihou_aux_fail(TF_KAIHOU_FAIL_AUX_MGR, mon, bdd, lock_ctx.attack_live, hunter, a6d, 0);
        return 0;
    }
    if (!sample_damage_coeffs(TF_RYUKI_KAIHOU_COEFF_IX, &plan, &kaihou_arm_coeff)) {
        volatile uint32_t *w = g_tf_ryuki_delivery_coeff + TF_RYUKI_KAIHOU_COEFF_IX * COEFF_WORDS;
        unsigned coeff_stage_seen = w[0] >> 24;
        kaihou_aux_fail(TF_KAIHOU_FAIL_ARM_COEFF, mon, bdd, lock_ctx.attack_live, hunter, a6d, coeff_stage_seen);
        return 0;
    }
    kaihou_arm_mv = mv_for_target_frozen(target_hp, &kaihou_arm_coeff);
    if (!kaihou_arm_mv) {
        kaihou_aux_fail(TF_KAIHOU_FAIL_ARM_MV, mon, bdd, lock_ctx.attack_live, hunter, a6d, lock_ctx.mgr);
        return 0;
    }
    kaihou_arm_ready = 1;
    if (mv_out)
        *mv_out = kaihou_arm_mv;
    if (pred_out)
        *pred_out = predict_aux_damage_at_mv(kaihou_arm_mv, &kaihou_arm_coeff);
    return 1;
}
int tf_ryuki_delivery_kaihou_fire(uint32_t mon, uint32_t bdd, uint16_t mv, unsigned *dmg_out) {
    if (!kaihou_arm_ready || !mv) {
        kaihou_aux_fail(TF_KAIHOU_FAIL_AUX_COEFF, mon, bdd, lock_ctx.attack_live, lock_ctx.hunter, 0xffu, 0);
        return 0;
    }
    if (!game_ptr(mon) || !game_ptr(bdd) || !game_ptr(lock_ctx.hunter)) {
        kaihou_aux_fail(TF_KAIHOU_FAIL_AUX_PTR, mon, bdd, lock_ctx.attack_live, lock_ctx.hunter, 0xffu, 0);
        return 0;
    }
    lock_ctx.mon = mon;
    lock_ctx.active = 1;
    uint8_t *mgr = *(uint8_t **)(uintptr_t)MAIN(0x1851fe0);
    lock_ctx.mgr = pointer((uint32_t)(uintptr_t)mgr) ? (uint32_t)(uintptr_t)mgr : 0;
    if (!lock_ctx.mgr) {
        kaihou_aux_fail(TF_KAIHOU_FAIL_AUX_MGR, mon, bdd, lock_ctx.attack_live, lock_ctx.hunter,
                        lock_ctx.attack[0x6d], 0);
        return 0;
    }
    unsigned obs = 0;
    int ok = fire_dispatch(mon, bdd, mv, 0, &obs);
    if (!ok)
        kaihou_aux_fail(TF_KAIHOU_FAIL_AUX_DISPATCH, mon, bdd, lock_ctx.attack_live, lock_ctx.hunter,
                        lock_ctx.attack[0x6d], lock_ctx.mgr);
    kaihou_arm_ready = 0;
    if (dmg_out)
        *dmg_out = obs;
    return ok ? 1 : 0;
}
#endif
