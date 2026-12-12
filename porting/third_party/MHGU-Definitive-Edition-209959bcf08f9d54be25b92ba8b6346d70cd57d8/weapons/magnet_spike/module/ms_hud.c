/* ms_hud.c: MHF's Magnet Spike HUD (beta 6; notes/mechanics.md "The HUD", tools/mshud.py).
 *
 * Class 5's HUD case builds the Charge Blade's gauge widget (build.py word 0x665b34: cUIOWeaponChargeAxe). For a
 * Magnet Spike hunter its layout load (vt+0x28 = 0x646350 -> 0x56e1a8, hooked) takes mhgu_de\ms_hud.gui instead of
 * hud14_chargeAx, and its update body 0x6463fc (hooked; vt+0x4c 0x6463e4 runs the base update first) is replaced: each
 * tick the layers' sprites (static cGUIObjTexture instances in element 5's tree) get MHF's frame, place, tint and
 * visibility, as MHF's 0x103399c0 / 0x101bdba0 / 0x101be1e0 draw them. Charge Blade hunters keep GU's load and
 * update. A Magnet Spike hunter's widget that kept GU's layout (our files missing) shows no gauge: 0x6463fc reads
 * Charge Blade values the class object does not have */
#include "ms.h"
#include "ms_hud.inc"

#define HUD_WIDGET_VT 0x1777e5c         /* cUIOWeaponChargeAxe's vtable (ctor 0x64629c, C) */
#define TEXTURE_VT    0x178fcc8         /* cGUIObjTexture's (its getDTI 0xa56a8c returns DTI 0x21234c8): position
                                           +0x80 / +0x84, size +0xb4 (set vt+0x70 = 0xa4fbf4), corner colours
                                           +0xa4..+0xb0 (alpha in the top byte), rect +0x10c */
#define DTI_RGUI      0x212619c         /* the GUI layout resource (0x56e1a8 loads layouts with it) */
#define HUD_MGR_PTR   0x1838d80         /* GOT: the pointer to the manager 0x276278 asks for the local hunter */
#define ROOT_ELEMENT  3                 /* Nul_charg_ax: GU shows / hides / moves the HUD through it */
#define LAYER_ELEMENT 5                 /* Anm_bottle2, at the screen origin in our layout */
#define GREY          0xff808080u       /* MHF's tint of the other form's icon, and both while sheathed */
#define WHITE         0xffffffffu

typedef void *(*hud_local_t)(void *mgr);
#define LOCAL_HUNTER FN(hud_local_t, 0x276278)
typedef void (*hud_visible_t)(void *inst, int on);
#define SET_VISIBLE FN(hud_visible_t, 0xa47950)   /* a sprite's "Visible" property (bit 0 of +0x54, its tree at
                                           +0x68 / +0x6c); elements (below) are a different class: 0x54533c */
typedef void (*hud_show_t)(void *gui, uint32_t element, int on);
#define ELEMENT_SHOW FN(hud_show_t, 0x54533c)
typedef void (*hud_f_t)(void *inst, float v);
#define SET_POS_X FN(hud_f_t, 0xa4ab2c)
#define SET_POS_Y FN(hud_f_t, 0xa4ab58)
typedef void (*hud_v4_t)(void *inst, const float *v);
#define SET_TEX_RECT FN(hud_v4_t, 0xa4fb58)
typedef void (*hud_col_t)(void *inst, const uint32_t *c);
static const uint32_t s_corner_set[4] = {0xa4dd10, 0xa4dd54, 0xa4dd98, 0xa4dddc};  /* VertexColor LT RT LB RB */
typedef void (*hud_res_t)(void *res);
#define RES_RELEASE FN(hud_res_t, 0x887660)
typedef void (*hud_setres_t)(void *widget, void *res);
typedef void (*hud_size_t)(void *inst, const float *wh);

static uint8_t *local_hunter(void)
{
    void **at = *(void ***)MAIN(HUD_MGR_PTR);
    void *mgr = at ? *at : 0;
    return mgr ? (uint8_t *)LOCAL_HUNTER(mgr) : 0;
}

static int magnet_spike(uint8_t *p)             /* the class byte GU's HUD switch 0x665b04 reads */
{
#ifdef WP_MULTI
    return p && wp_hunter_kind(p) == WP_MS;
#else
    uint8_t *info = p ? FIELD(uint8_t *, p, 0x13c4) : 0;
    return info && info[0x4d4] == MS_CLASS;
#endif
}

/* hook 0x56e1a8 (r0 = a HUD widget, r1 = its layout's file ID): the Charge Blade gauge of a Magnet Spike hunter
 * loads ours; nonzero = replaced */
int ms_hud_load_c(uint32_t *regs)
{
    uint8_t *w = (uint8_t *)regs[R0];
    if (!w || FIELD(uint32_t, w, 0) != MAIN(HUD_WIDGET_VT) || !magnet_spike(local_hunter())) return 0;
    uint8_t *res = (uint8_t *)ms_resource(DTI_RGUI, "mhgu_de\\ms_hud");
    static int s_n;
    if (!res || !FIELD(void *, res, 0x64)) {
        if (res) RES_RELEASE(res);
        if (s_n++ < 4) logf("msport: HUD: mhgu_de\\ms_hud not loaded: GU's gauge");
        return 0;
    }
    ((hud_setres_t)(uintptr_t)MS_VT(w, 0x2c))(w, res);  /* as 0x56e1a8: the widget takes its own reference */
    RES_RELEASE(res);
    if (s_n++ < 4) logf("msport: HUD: Magnet Spike layout %x for widget %x", (uint32_t)(uintptr_t)res,
                        (uint32_t)(uintptr_t)w);
    regs[R0] = 0;
    return 1;
}

static uint8_t *element(uint8_t *gui, uint32_t k)   /* cGUI's objects, as 0x54533c indexes them */
{
    uint32_t n = FIELD(uint32_t, gui, 0x298);
    uint8_t **list = k < n ? FIELD(uint8_t **, gui, 0xf8) : FIELD(uint8_t **, gui, 0x294);
    if (k >= n) k -= n;
    return list ? list[k] : 0;
}

/* frame f's texture rect drawn w x h at (x, y) in colour c; every setter compares first (no redundant redraws) */
static void put_rect(uint8_t *inst, float x, float y, float w, float h, const float *uv, uint32_t c)
{
    SET_POS_X(inst, x);
    SET_POS_Y(inst, y);
    float wh[2] = {w, h};
    ((hud_size_t)(uintptr_t)MS_VT(inst, 0x70))(inst, wh);
    SET_TEX_RECT(inst, uv);
    for (int i = 0; i < 4; i++) FN(hud_col_t, s_corner_set[i])(inst, &c);
    SET_VISIBLE(inst, 1);
}

static void put(uint8_t *inst, uint32_t frame, int x, int y, uint32_t c)   /* a frame at its anchor (x, y) */
{
    const struct ms_hudf *f = &ms_hudf[frame];
    if (!f->w || !f->h) { SET_VISIBLE(inst, 0); return; }
    float uv[4] = {f->u, f->v, (float)(f->u + f->uw), (float)(f->v + f->vh)};
    put_rect(inst, (float)(x + f->x), (float)(y + f->y), f->w, f->h, uv, c);
}

static int whole(float age_plus_1, int last)       /* a timer's whole ticks since it started, at most last */
{
    int k = (int)(age_plus_1 - 1.0f);
    return k < 0 ? 0 : k > last ? last : k;
}

static void icon(uint8_t *inst, struct ms_state *s, int m, int clock, int drawn)
{
    uint32_t tint = s->mode == m && drawn ? WHITE : GREY, f;
    if (s->mag[m] == 1) f = (m ? HUDF_IMP_ACTIVE : HUDF_CUT_ACTIVE) + clock % HUDF_CUT_ACTIVE_N;
    else if (s->mag[m] == 2) f = m ? HUDF_IMP_LOCK : HUDF_CUT_LOCK;
    else if (s->mag_v[m] >= 1000.0f) f = (m ? HUDF_IMP_READY : HUDF_CUT_READY) + clock % HUDF_CUT_READY_N;
    else if (s->mag_v[m] >= 500.0f) f = m ? HUDF_IMP_MID : HUDF_CUT_MID;
    else f = m ? HUDF_IMP_LOW : HUDF_CUT_LOW;
    put(inst, f, HUDP_ICON_X + 36 * m, HUDP_ICON_Y, tint);
}

static void box(uint8_t *inst, uint32_t alpha)     /* MHF's dark box behind the buttons (0x101bdeda) */
{
    const struct ms_hudf *f = &ms_hudf[HUDF_WHITE];     /* white texels, sampled inside the block */
    float uv[4] = {(float)(f->u + 1), (float)(f->v + 1), (float)(f->u + f->uw - 1), (float)(f->v + f->vh - 1)};
    put_rect(inst, HUDP_BOX_X, HUDP_BOX_Y, HUDP_BOX_W, HUDP_BOX_H, uv, alpha << 24);
}

static void draw(uint8_t **layer, uint8_t *p, struct ms_state *s)
{
    uint8_t on[MS_HUD_LAYERS];
    for (int i = 0; i < MS_HUD_LAYERS; i++) on[i] = 0;
#define PUT(l, ...) do { put(layer[l], __VA_ARGS__); on[l] = 1; } while (0)
    int clock = (int)s->hud.clock, g = s->gauge;
    int drawn = ms_drawn(p);
    PUT(HUDL_FRAME, HUDF_FRAME, HUDP_GAUGE_X, HUDP_GAUGE_Y, WHITE);
    const struct ms_hudf *fill = &ms_hudf[HUDF_FILL];
    int fw = (fill->w * g + 5000) / 10000;              /* MHF: anim 0x40's width x gauge / 10000 */
    if (fw > 0) {
        float uv[4] = {fill->u, fill->v, (float)(fill->u + fill->uw), (float)(fill->v + fill->vh)};
        put_rect(layer[HUDL_FILL], (float)(HUDP_GAUGE_X + fill->x), (float)(HUDP_GAUGE_Y + fill->y), (float)fw,
                 fill->h, uv, WHITE);
        on[HUDL_FILL] = 1;
    }
    PUT(HUDL_DIVIDERS, HUDF_DIVIDERS, HUDP_GAUGE_X, HUDP_GAUGE_Y, WHITE);
    int attract = 0, repel = 0;
    ms_hud_ranges(p, s, &attract, &repel);
    if (repel) PUT(HUDL_HORSESHOE, HUDF_REPEL, HUDP_GAUGE_X, HUDP_GAUGE_Y, WHITE);          /* repel wins */
    else if (attract) PUT(HUDL_HORSESHOE, HUDF_ATTRACT, HUDP_GAUGE_X, HUDP_GAUGE_Y, WHITE);
    if (s->hud.spend) PUT(HUDL_SPEND, HUDF_SPEND + whole(s->hud.spend, HUDF_SPEND_N - 1), HUDP_GAUGE_X, HUDP_GAUGE_Y,
                          WHITE);
    for (int i = 0; i < 5; i++) {
        if (g < (i + 1) * 2000) continue;
        int seg = HUDL_SEG0 + 2 * i, shine = HUDL_SHIMMER0 + 2 * i, x = HUDP_SEG_X + 24 * i;
        if (s->hud.bar[i]) {
            PUT(seg, HUDF_FLASH + whole(s->hud.bar[i], HUDF_FLASH_N - 1), x, HUDP_SEG_Y, WHITE);
            continue;
        }
        PUT(seg, HUDF_SEG, x, HUDP_SEG_Y, WHITE);
        int k = clock % 46;                             /* MHF's glare sweep: ticks 1..15 of 46 (0x10339d43) */
        if (k < 1 || k > 15) continue;
        const struct ms_hudf *f = &ms_hudf[HUDF_SHIMMER];
        int u = f->u + (0x0d02 - 57 * k) / 15 - 165;
        float uv[4] = {(float)u, f->v, (float)(u + 21), (float)(f->v + f->vh)};
        put_rect(layer[shine], (float)x, HUDP_SHIMMER_Y, 21, 12, uv, WHITE);
        on[shine] = 1;
    }
    icon(layer[HUDL_ICON_CUT], s, 0, clock, drawn);
    icon(layer[HUDL_ICON_IMPACT], s, 1, clock, drawn);
    on[HUDL_ICON_CUT] = on[HUDL_ICON_IMPACT] = 1;

    uint32_t no = FIELD(uint16_t, p, 0x2506) == 0x10 ? FIELD(uint16_t, p, 0x250a) : 0;
    if (s->pin_mon && (no == 98 || no == 99)) {         /* the struggle (MHF 0x101bdba0) */
        PUT(HUDL_PIN_BAR, HUDF_PIN_BAR, HUDP_PIN_BAR_X, HUDP_PIN_BAR_Y, WHITE);
        float done = s->qte / MS_QTE_WIN;               /* the mashing toward the finisher (beta 6 decision 5) */
        done = done < 0 ? 0 : done > 1 ? 1 : done;
        int shake = s->hud.mash ? whole(s->hud.mash, HUDF_PIN_BLUE_N - 1) : 0;
        PUT(HUDL_PIN_SLIDER, (done >= 0.75f ? HUDF_PIN_RED : HUDF_PIN_BLUE) + shake,
            HUDP_PIN_BAR_X + (int)(done * 122.0f), HUDP_PIN_BAR_Y + 1, WHITE);
        box(layer[HUDL_PIN_BOX], 0xa0);
        on[HUDL_PIN_BOX] = 1;
        int dx = s->hud.press[0] ? 4 - whole(s->hud.press[0], 4) : 0;    /* a press drops its button 4 px */
        int da = s->hud.press[1] ? 4 - whole(s->hud.press[1], 4) : 0;
        PUT(HUDL_BTN_X, HUDF_BTN_X, HUDP_BTN_X_X, HUDP_BTN_X_Y + dx, WHITE);
        PUT(HUDL_BTN_A, HUDF_BTN_A, HUDP_BTN_A_X, HUDP_BTN_A_Y + da, WHITE);
    }
    if (s->hud.finish && (no == 105 || no == 157)) {    /* the finisher's burst (MHF 0x101be1e0, triggered) */
        int t = whole(s->hud.finish, HUDF_FINISH_N - 1);
        float fade = sinf_gu(t * 0.04f);
        box(layer[HUDL_PIN_BOX], (uint32_t)((1.0f - (fade > 0 ? fade : 0)) * 160.0f));
        on[HUDL_PIN_BOX] = 1;
        PUT(HUDL_FINISH, HUDF_FINISH + t, HUDP_FINISH_X, HUDP_FINISH_Y, WHITE);
    }
#undef PUT
    for (int i = 0; i < MS_HUD_LAYERS; i++) if (!on[i]) SET_VISIBLE(layer[i], 0);
}

/* hook 0x6463fc (r0 = the widget), the gauge widget's update body; nonzero = replaced */
int ms_hud_c(uint32_t *regs)
{
    uint8_t *w = (uint8_t *)regs[R0];
    if (!w) return 0;
    uint8_t *res = FIELD(uint8_t *, w, 4), *gui = FIELD(uint8_t *, w, 0x24), *p = local_hunter();
    if (!res || !ms_path_has(res, "ms_hud")) {
        if (!magnet_spike(p)) return 0;                 /* GU's layout: GU's update */
        for (uint32_t k = 0; gui && k < 6; k++) if (k != ROOT_ELEMENT) ELEMENT_SHOW(gui, k, 0);
        return 1;
    }
    uint8_t *root = gui ? element(gui, ROOT_ELEMENT) : 0, *ours = gui ? element(gui, LAYER_ELEMENT) : 0;
    uint8_t **tree = ours ? FIELD(uint8_t **, ours, 0xd8) : 0;
    /* the tree holds its animation record's instance count (GU allocates it so, 0xa38c28): never read past it */
    uint8_t *player = ours ? FIELD(uint8_t *, ours, 0xdc) : 0, *rec = player ? FIELD(uint8_t *, player, 0x9c) : 0;
    if (!root || !tree || !rec || FIELD(uint16_t, rec, 4) < MS_HUD_FIRST_SUB + MS_HUD_LAYERS) return 1;
    uint8_t **layer = tree + MS_HUD_FIRST_SUB;
    for (int i = 0; i < MS_HUD_LAYERS; i++)
        if (!layer[i] || FIELD(uint32_t, layer[i], 0) != MAIN(TEXTURE_VT)) {
            static int s_bad;
            if (!s_bad++) logf("msport: HUD: layer %d is not a texture sprite", i);
            return 1;
        }
    for (uint32_t k = 0; k < 5; k++) if (k != ROOT_ELEMENT) ELEMENT_SHOW(gui, k, 0);  /* GU's shield and vials */
    int shown = (FIELD(uint32_t, root, 0x54) & 3) == 3;   /* GU's element "shown" (0x545380) */
    ELEMENT_SHOW(gui, LAYER_ELEMENT, shown);
    struct ms_state *s = p ? ms_find(p) : 0;
    if (!shown || !s) {
        for (int i = 0; i < MS_HUD_LAYERS; i++) SET_VISIBLE(layer[i], 0);
        return 1;
    }
    draw(layer, p, s);
    return 1;
}
