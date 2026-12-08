/* W3r: Tonfa hand controller runtime (attach + Layer 0 w11w + Layer 1 w11t0).
 * Verified against mhfo-hd.dll (W3) and MHGU 1.4 mem.bin (24c208c3...).
 * Never calls 0x53a164 on weapon models (uses uModel::setMotion 0x954640). */
#include "ms.h"
#include "tf_resources.h"
#include "tf_hand.h"
#ifdef WP_TF_ENGINE
#include "tf_engine.h"
#endif

#ifdef WP_TF_RESOURCES

typedef uint32_t (*tf_has_mot_t)(void *model, uint32_t mot_id);
typedef void (*tf_set_mot_t)(void *model, uint32_t layer, uint32_t mot_id,
                             uint32_t flags, float blend, float frame, float speed);
#define TF_IS_PROWLER FN(ms_p_t, 0x27b918)
#define TF_HAS_MOTION FN(tf_has_mot_t, 0x953b10)
#define TF_SET_MODEL_MOTION FN(tf_set_mot_t, 0x954640)

/* Exact Frontier 0x1185dcf8..0x1185dd78 records compensated for W4's baked
 * joint-1 TURN = Ry(-90 deg) (E1, W3 1.2, model_manifest.json).
 * Euler order is Rz(rz) * Ry(ry) * Rx(rx), matching 0x8a7dc4 rot_order == 0. */
static const struct tf_attach_pose s_tf_poses[2][2] = {
    /* Part 0 (Right / Half A, MHF bones 0..8) */
    {
        /* [0][0] Sheathed on hips: MHF bone 2 -> GU joint 0, scale 0.9 */
        { 0u, 2u, 0.899999976f, { 17.5f, -9.0f, -3.0f },
          { 1.623188019f, 0.034858726f, -2.912872076f, 0.0f } },
        /* [0][1] Drawn in right hand: MHF bone 14 -> GU joint 8, scale 1.0 */
        { 8u, 1u, 1.0f, { 8.600000381f, 0.0f, 10.0f },
          { 1.570796371f, 0.0f, 1.570796371f, 0.0f } },
    },
    /* Part 1 (Left / Half B, MHF bones 9..17) */
    {
        /* [1][0] Sheathed on hips: MHF bone 2 -> GU joint 0, scale 0.9 */
        { 0u, 2u, 0.899999976f, { -17.5f, -9.0f, -3.0f },
          { 1.623188019f, -0.034858812f, 2.912872314f, 0.0f } },
        /* [1][1] Drawn in left hand: MHF bone 18 -> GU joint 12, scale 1.0 */
        { 12u, 1u, 1.0f, { -8.600000381f, 0.0f, 10.0f },
          { 1.570796371f, 0.0f, -1.570796371f, 0.0f } },
    },
};

/* Frontier 7x7 transition matrix DAT_11617780 (W3 2.3).
 * Row 2 and column 2 belong to the cut Mid reach mode and are absent from
 * w11t0/w11t1; marked -1 so an unpopulated slot is never selected. */
static const int8_t s_aux_trans[7][7] = {
    {  1,  7, -1,  9, 10, -1, -1 }, /* 0: Stow  */
    { 13,  2, -1, 20, -1, 32, 40 }, /* 1: Short */
    { -1, -1, -1, -1, -1, -1, -1 }, /* 2: Mid (cut) */
    { 15, 23, -1,  4, 28, 34, 42 }, /* 3: Long  */
    { 16, 25, -1, 29, -1, 35, 43 }, /* 4: Armed */
    { -1, 36, -1, 38, 39, -1, -1 }, /* 5: Fire  */
    { -1, 44, -1, 46, 47, -1, -1 }, /* 6: Ryuki */
};

/* Exact w11t0 / w11t1 clip durations (max_key_time, 60 Hz frames, W3/W4). */
static float tf_aux_duration(uint8_t slot)
{
    switch (slot) {
    case 1: case 2: case 4:
        return 2.0f;
    case 28:
        return 4.0f;
    case 7: case 9: case 10: case 13: case 15: case 16:
    case 23: case 25: case 29:
        return 6.0f;
    case 36: case 38: case 39: case 44: case 46: case 47:
        return 14.0f;
    case 32: case 34: case 35: case 40: case 42: case 43:
        return 22.0f;
    case 20:
        return 30.0f;
    default:
        return 2.0f;
    }
}

static int tf_is_tonfa(uint8_t *p)
{
    if (!p || TF_IS_PROWLER(p)) return 0;
    struct wp_identity id = wp_hunter_identity(p);
    return id.kind == WP_TONFA && wp_populated(id);
}

static int tf_weapon_part(uint8_t *p, uint8_t *w)
{
    if (!p || !w) return -1;
    if (FIELD(uint8_t *, p, 0x23a0) == w) return 0;
    if (FIELD(uint8_t *, p, 0x23a4) == w) return 1;
    return -1;
}

static int tf_is_special_common_mot(uint32_t mot)
{
    return mot == 5002u || mot == 5080u || mot == 5003u || mot == 5009u ||
           mot == 5011u || mot == 5149u || mot == 5153u;
}

/* Frontier FUN_10b7ce90 case 0xb (W3 1.3): exact hand vs hip decision.
 * Six common motions override drawn state on f >= threshold + speed, where
 * Frontier speed (player+0x1e0) is normally 2.0 frames per 30 Hz tick. */
static int tf_in_hand(uint8_t *p, unsigned part, uint32_t mot, float f)
{
    if (FIELD(uint32_t, p, 0x13c8) != 0u) return 0;
    float mot_spd = MS_MOT_SPEED(p);
    float spd = mot_spd > 0.0f ? mot_spd * 2.0f : 2.0f;
    switch (mot) {
    case 5002u: case 5080u: /* MHF 1002 Draw */
        return f >= 10.0f + spd;
    case 5003u: /* MHF 1003 Standing Sheathe */
        return part == 0u ? (f < 38.0f + spd) : (f < 66.0f + spd);
    case 5009u: /* MHF 1009 Run Sheathe */
        return part == 0u ? (f < 66.0f + spd) : (f < 56.0f + spd);
    case 5011u: /* MHF 1010 Quick / Item Sheathe */
        return part == 0u ? (f < 68.0f + spd) : (f < 56.0f + spd);
    case 5149u: /* MHF 1209 Whetstone */
        return part == 0u ? (f >= 12.0f + spd && f < 246.0f + spd)
                          : (f >= 20.0f + spd && f < 254.0f + spd);
    case 5153u: /* MHF 1210 Item Use */
        return part == 0u ? (f >= 12.0f + spd && f < 332.0f + spd)
                          : (f >= 20.0f + spd && f < 340.0f + spd);
    default:
        return ms_drawn(p) != 0;
    }
}

void tf_hand_cmd(TfHandState *h, unsigned part, unsigned cmd, unsigned mode)
{
    if (!h || part > 1u || cmd > 4u) return;
    unsigned r = mode % 3u;
    int8_t st;
    switch (cmd) {
    case 0u: st = 0; break;
    case 1u: st = (r == 2u) ? 3 : 1; break; /* 0x119a5118: [1, 2(cut), 3] */
    case 2u: st = (r == 2u) ? 4 : 1; break; /* 0x119a511c: [1, 2(cut), 4] */
    case 3u: st = 5; break;
    case 4u: st = 6; break;
    default: return;
    }
    h->pending[part] = st;
}

void tf_hand_direct(TfHandState *h, unsigned part, uint8_t state)
{
    if (!h || part > 1u || state >= 7u || state == 2u) return;
    h->pending[part] = (int8_t)state;
}

void tf_hand_event(struct tf_state *s, unsigned part, unsigned cmd)
{
#ifdef WP_TF_ENGINE
    if (!s || part > 1u || cmd > 4u) return;
    tf_hand_cmd(&s->hand, part, cmd, s->mode);
#else
    (void)s; (void)part; (void)cmd;
#endif
}

static void tf_hand_init(TfHandState *h, int drawn, unsigned mode)
{
    uint8_t st = drawn ? ((mode % 3u == 2u) ? 3u : 1u) : 0u;
    uint8_t sl = (uint8_t)s_aux_trans[st][st];
    float dur = tf_aux_duration(sl);
    for (unsigned i = 0; i < 2u; i++) {
        h->cur[i] = st;
        h->pending[i] = -1;
        h->active[i] = 0u;
        h->slot[i] = sl;
        h->cframe[i] = 0.0f;
        h->end_frame[i] = dur;
        h->last_mot[i] = 0xffffffffu;
        h->trig_mask[i] = 0u;
    }
    h->inited = 1u;
}

/* Frontier common-action aux triggers (W3 2.4 callers #3-#6). */
static void tf_hand_common_triggers(TfHandState *h, unsigned part, uint32_t mot,
                                    float f, unsigned mode)
{
    if (mot != h->last_mot[part] || f < 1.0f) {
        if (mot != h->last_mot[part] || (h->trig_mask[part] && f < 1.0f))
            h->trig_mask[part] = 0u;
        h->last_mot[part] = mot;
    }
    uint8_t m = h->trig_mask[part];
    switch (mot) {
    case 5002u: case 5080u: /* Draw 1002: P0@f8, P1@f12 cmd=1 */
        if (!(m & 1u) && f >= (part == 0u ? 8.0f : 12.0f)) {
            h->trig_mask[part] |= 1u;
            tf_hand_cmd(h, part, 1u, mode);
        }
        break;
    case 5003u: /* Stand Sheathe 1003: P0@f18, P1@f30 cmd=0 */
        if (!(m & 1u) && f >= (part == 0u ? 18.0f : 30.0f)) {
            h->trig_mask[part] |= 1u;
            tf_hand_cmd(h, part, 0u, mode);
        }
        break;
    case 5009u: /* Run Sheathe 1009: P1@f26, P0@f38 cmd=0 */
        if (!(m & 1u) && f >= (part == 0u ? 38.0f : 26.0f)) {
            h->trig_mask[part] |= 1u;
            tf_hand_cmd(h, part, 0u, mode);
        }
        break;
    case 5011u: /* Quick Sheathe 1010: P0@f40, P1@f40 cmd=0 */
        if (!(m & 1u) && f >= 40.0f) {
            h->trig_mask[part] |= 1u;
            tf_hand_cmd(h, part, 0u, mode);
        }
        break;
    case 5149u: /* Whetstone 1209: P1@f12/P0@f22 direct=3; P0@f200/P1@f212 cmd=0 */
        if (!(m & 1u) && f >= (part == 0u ? 22.0f : 12.0f)) {
            h->trig_mask[part] |= 1u;
            tf_hand_direct(h, part, 3u);
        }
        if (!(m & 2u) && f >= (part == 0u ? 200.0f : 212.0f)) {
            h->trig_mask[part] |= 2u;
            tf_hand_cmd(h, part, 0u, mode);
        }
        break;
    case 5153u: /* Item 1210: P1@f12/P0@f22 direct=3; P0@f288/P1@f300 cmd=0 */
        if (!(m & 1u) && f >= (part == 0u ? 22.0f : 12.0f)) {
            h->trig_mask[part] |= 1u;
            tf_hand_direct(h, part, 3u);
        }
        if (!(m & 2u) && f >= (part == 0u ? 288.0f : 300.0f)) {
            h->trig_mask[part] |= 2u;
            tf_hand_cmd(h, part, 0u, mode);
        }
        break;
    default:
        break;
    }
}

static void tf_apply_layer(uint8_t *w, unsigned layer, uint16_t mot_id,
                           float frame, float speed)
{
    unsigned off_id = layer == 0u ? 0x4b4u : 0x5f4u;
    unsigned off_fl = layer == 0u ? 0x4bcu : 0x5fcu;
    unsigned off_fr = layer == 0u ? 0x4fcu : 0x63cu;
    if (FIELD(uint16_t, w, off_id) != mot_id) {
        TF_SET_MODEL_MOTION(w, layer, mot_id, 0u, 0.0f, frame, speed);
    }
    FIELD(float, w, off_fr) = frame;
    FIELD(uint32_t, w, off_fl) |= 0x10u;
}

int tf_attach_c(uint32_t *r)
{
    uint8_t *w = (uint8_t *)r[R0], *p = (uint8_t *)r[R1];
    if (!tf_is_tonfa(p)) return 0;
    /* Smithy floating solo weapon preview (hunter+0x13c8 == 3): native
     * 0x3078d8 returns early so 0x307c8c positions both parts upright from
     * PWL disp=0 (with W4's baked TURN = Ry(-90 deg)). */
    if (FIELD(uint32_t, p, 0x13c8) == 3u) return 0;
    int part = tf_weapon_part(p, w);
    if (part < 0) return 0;
    uint32_t mot = CUR_MOTION(p);
    float f = FIELD(float, p, 0x500);
    int hand = tf_in_hand(p, (unsigned)part, mot, f);
    return tf_attach_pose(p, w, (unsigned)part, &s_tf_poses[part][hand ? 1 : 0]);
}

int wp_tf_weapon_sync_c(uint32_t *r)
{
    uint8_t *w = (uint8_t *)r[R0], *p = (uint8_t *)r[R1];
    if (!tf_is_tonfa(p)) return 0;
    int part_i = tf_weapon_part(p, w);
    if (part_i < 0) return 0;
    unsigned part = (unsigned)part_i;

    uint32_t mot = CUR_MOTION(p);
    FIELD(uint32_t, w, 0x13c4) = mot;

    uint32_t pmode = FIELD(uint32_t, p, 0x13c8);
    if (pmode != 0u) {
        /* Village (1), Status/Equip/Box (2), Guild Card/Cutscene (4/5): folded
         * stowed pose (slot 1). Smithy solo weapon preview (3): Short open
         * display pose (slot 2). */
        uint16_t aux_slot = (pmode == 3u) ? 2u : 1u;
        tf_apply_layer(w, 0u, 1u, 0.0f, 1.0f);
        tf_apply_layer(w, 1u, (uint16_t)(0x100u | aux_slot), 0.0f, 0.0f);
        return 1;
    }

    float body_frame = FIELD(float, p, 0x500);
    uint16_t l0_slot = 1u;
    float l0_frame = 0.0f;
    if (mot >= 5000u && mot < 5256u) {
        uint16_t cand = (uint16_t)(mot - 5000u);
        if (TF_HAS_MOTION(w, cand)) {
            l0_slot = cand;
            l0_frame = body_frame;
        }
    }
    tf_apply_layer(w, 0u, l0_slot, l0_frame, 1.0f);

#ifdef WP_TF_ENGINE
    struct tf_state *s = wp_tf_find(p);
    if (s) {
        TfHandState *h = &s->hand;
        int drawn = ms_drawn(p) != 0;
        unsigned reach = s->mode;
        if (!h->inited) tf_hand_init(h, drawn, reach);

        if (tf_is_special_common_mot(mot)) {
            tf_hand_common_triggers(h, part, mot, body_frame, reach);
        } else {
            h->last_mot[part] = mot;
            h->trig_mask[part] = 0u;
            /* Frontier FUN_113339a0 per-frame guard: skip active combat
             * actions (group == 1); outside combat keep aux aligned with
             * drawn/hip state and current reach mode. */
            if (!(s->enabled && s->group == 1u)) {
                int in_hand = tf_in_hand(p, part, mot, body_frame);
                if (!drawn || !in_hand) {
                    tf_hand_cmd(h, part, 0u, reach);
                } else if (FIELD(uint32_t, p, 0x2510) & MS_GUARDING) {
                    tf_hand_cmd(h, part, 2u, reach);
                } else {
                    tf_hand_cmd(h, part, 1u, reach);
                }
            }
        }

        /* Frontier FUN_11333bc0: consume pending ONLY when active == 0. */
        if (!h->active[part] && h->pending[part] >= 0 && h->pending[part] < 7) {
            uint8_t pend = (uint8_t)h->pending[part];
            if (h->cur[part] != pend) {
                int8_t sl = (h->cur[part] < 7u) ? s_aux_trans[h->cur[part]][pend] : -1;
                if (sl < 0) sl = s_aux_trans[pend][pend];
                if (sl > 0) {
                    h->slot[part] = (uint8_t)sl;
                    h->cframe[part] = 0.0f;
                    h->end_frame[part] = tf_aux_duration((uint8_t)sl);
                    h->active[part] = 1u;
                }
                h->cur[part] = pend;
            }
            h->pending[part] = -1;
        }

        /* Sample at current cframe, then advance (exact FUN_108ff280 order). */
        float l1_frame = h->cframe[part];
        uint16_t l1_id = (uint16_t)(0x100u | h->slot[part]);
        tf_apply_layer(w, 1u, l1_id, l1_frame, 0.0f);

        float dt = FIELD(float, p, 0x1c);
        float mot_spd = MS_MOT_SPEED(p);
        float step = (dt > 0.0f && mot_spd > 0.0f) ? (dt * mot_spd) : 0.0f;
        if (h->active[part] && step > 0.0f) {
            float next = h->cframe[part] + step;
            if (next <= h->end_frame[part]) {
                h->cframe[part] = next;
            } else {
                h->cframe[part] = h->end_frame[part];
                h->active[part] = 0u;
            }
        }
        return 1;
    }
#endif

    /* Fallback without quest VM sidecar (e.g. non-Recomp target). */
    int in_hand = tf_in_hand(p, part, mot, body_frame);
    tf_apply_layer(w, 1u, (uint16_t)(0x100u | (in_hand ? 2u : 1u)), 0.0f, 0.0f);
    return 1;
}

int wp_tf_lobby_swap_c(uint32_t *r, uint32_t r7, uint32_t r9)
{
    const uint8_t *info = (const uint8_t *)r[R0];
    const uint8_t *entry = (const uint8_t *)r7;
    const uint8_t *p = (const uint8_t *)r9;
    if (!info || !entry || !p) return 0;
    if (FIELD(uint8_t, info, 0x4d4) != MS_CLASS) return 0;
    uint16_t eq_type = FIELD(uint16_t, entry, 4) & 31u;
    if (!wp_custom_type(eq_type)) return 0; /* L1-A: stored namespace */
    struct wp_identity nid = wp_resolve(eq_type, FIELD(uint16_t, entry, 6));
    if(eq_type==WP_TONFA_FINAL_TYPE && !wp_populated(nid))return 0;
    int want_p1 = (wp_is_tonfa(nid) && wp_populated(nid)) ? 1 : 0;
    int have_p1 = FIELD(uint8_t *, p, 0x23a4) != 0 ? 1 : 0;
    if (have_p1 != want_p1) {
        /* Force 0x286274 (ldrb r8, [r0, #0x4d4]) to read 0xff != MS_CLASS(5).
         * r0 is immediately overwritten by 0x286278 (ldrh r0, [r7, #4]);
         * [sl] still holds the real mPlayerInfo for 0x2862ac's vt[+0x160]
         * rebuild (uPlayerLobby sl=0/1 and uPlayerPreview sl=2). */
        static const uint8_t s_diff_class = 0xffu;
        r[R0] = (uint32_t)(uintptr_t)&s_diff_class - 0x4d4u;
    }
    return 0;
}

#else
void tf_hand_cmd(TfHandState *h, unsigned part, unsigned cmd, unsigned mode)
{ (void)h; (void)part; (void)cmd; (void)mode; }
void tf_hand_direct(TfHandState *h, unsigned part, uint8_t state)
{ (void)h; (void)part; (void)state; }
void tf_hand_event(struct tf_state *s, unsigned part, unsigned cmd)
{ (void)s; (void)part; (void)cmd; }
int tf_attach_c(uint32_t *r) { (void)r; return 0; }
int wp_tf_weapon_sync_c(uint32_t *r) { (void)r; return 0; }
int wp_tf_lobby_swap_c(uint32_t *r, uint32_t r7, uint32_t r9)
{ (void)r; (void)r7; (void)r9; return 0; }
#endif
