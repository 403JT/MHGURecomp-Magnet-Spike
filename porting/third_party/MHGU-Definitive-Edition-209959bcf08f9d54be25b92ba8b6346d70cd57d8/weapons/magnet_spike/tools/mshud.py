"""mshud.py: the Magnet Spike's HUD (beta 6: MHF's own Magnet Spike HUD) and its aim reticle.

Class 5 drives the Charge Blade's gauge widget (build.py word 0x665b34). For a Magnet Spike hunter the module loads
mhgu_de\\ms_hud.gui in place of that widget's layout (eng\\GUI\\01_quest\\hud\\hud14_chargeAx, quest_eng.arc) and
drives it itself (module/ms_hud.c); Charge Blade hunters keep GU's. build() makes
  romfs/nativeNX/mhgu_de/ms_hud.tex   MHF's HUD pieces rendered as MHF draws them (tools/mhfhud.py: dat/mhf_90c.bin
                                      entry 20 over entry 4, the animations frame by frame) plus GU's X / A buttons
  romfs/nativeNX/mhgu_de/ms_hud.gui   GU's gauge layout with one sprite per HUD layer appended to its last element,
                                      that element moved to the screen's origin
  gen/ms_hud.inc                      the frames' texture rectangles and screen offsets for the module
The HUD (notes/mechanics.md "The HUD"): MHF 0x103399c0 (gauge, fill, dividers, attract / repel horseshoe, bar-spend
flash, full-bar segments with fill burst and shimmer, both forms' Magnetise icons), 0x101bdba0 (the pin struggle bar),
0x101be1e0 (the FINISH burst).

  mshud.py                  build()
  mshud.py reticle [DIR]    MHF's aim reticle on GU's scope HUD (build_reticle): DIR/ms_reticle{0,1,2}.tex, default
                            weapons/magnet_spike/romfs/nativeNX/mhgu_de; prints the static check
"""
import os, struct, sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
WEAPON = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(WEAPON))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import paths, tex, arcpack                                     # noqa: E402
sys.path.append(paths.GU_PY)
from romfs import RomFS                                       # noqa: E402
sys.path.insert(0, HERE)
import mhfhud, guilayout                                      # noqa: E402


def gu_arc(data):
    # HUD conversion needs ARC entries only, not 4U tables or a disassembly.
    return {path: blob for path, _, blob in arcpack.read(data)[1]}

HDUI_QUEST = os.path.expanduser('~/.config/Ryujinx/mods/contents/0100770008dd8000/HD UI v4/romfs/nativeNX/eng/arc/'
                                'quest_eng.arc')
MHF_ART = os.path.join(ROOT, 'dump', 'mhf', 'ui', 'mhf_90c_04.png')
MHF_BANK = os.path.join(ROOT, 'dump', 'mhf', 'ui', 'mhf_90c_20.bin')
ROMFS_DIR = os.path.join(WEAPON, 'romfs', 'nativeNX', 'mhgu_de')
INC = os.path.join(WEAPON, 'gen', 'ms_hud.inc')

# ------------------------------------------------------------------------------------------------------------- placing
# Screen positions (1280 x 720). MHF draws the gauge at (200, 40), right of its sharpness gauge; the user chose GU's
# weapon-gauge place under the sharpness gauge (beta 6 decision), so everything MHF places from the gauge moves by
# GAUGE - (200, 40), and the form icons take MHF's other arrangement beside the gauge (0x10339e06: x + 130, y 48). The
# pin struggle and FINISH stay centred as MHF's.
GAUGE = (104, 60)
SEG = (GAUGE[0] + 27, GAUGE[1] + 15)          # full-bar segment 0; the others every 24 (0x10339c14)
SHIMMER_Y = GAUGE[1] + 14                     # the shimmer quad, 21 x 12 (0x10339d7c)
ICON = (GAUGE[0] + 157, GAUGE[1] + 8)         # Cutting's icon; Impact's 36 right
PIN_BAR = (553, 354)                          # 0x101bdd11: the 174 x 13 bar centred
PIN_BOX = (528, 305, 225, 30)                 # 0x101bdeda: the dark box behind the buttons
BUTTONS = ((610, 308), (646, 308))            # GU's X and A, centred in that box (MHF shows its own glyphs there)
FINISH = (650, 320)                           # 0x101be5a2

# GU's button glyphs in GUI/02_common/font/button_festa_00_ID (the real 256 x 256 texture), 24 x 24
GU_BUTTONS = {'BTN_X': (24, 0, 48, 24), 'BTN_A': (72, 0, 96, 24)}
FONT_PATH = 'eng\\GUI\\02_common\\font\\button_festa_00_ID'
GAUGE_GUI = 'eng\\GUI\\01_quest\\hud\\hud14_chargeAx'

ATLAS_W, ATLAS_H = 2048, 1024                 # 2 texels per screen pixel (FINISH 1), the layout declares half;
                                              # RGBA8: BC3 visibly damages MHF's pixel art (3 % of pixels > 16 / 255)
LAYOUT_W, LAYOUT_H = ATLAS_W // 2, ATLAS_H // 2

# the layers, back to front, as MHF draws them: (name, additive)
LAYERS = ([('FRAME', 0), ('FILL', 0), ('DIVIDERS', 0), ('HORSESHOE', 0), ('SPEND', 0)] +
          [(n % i, a) for i in range(5) for n, a in (('SEG%d', 0), ('SHIMMER%d', 1))] +
          [('ICON_CUT', 0), ('ICON_IMPACT', 0), ('PIN_BAR', 0), ('PIN_SLIDER', 0), ('PIN_BOX', 0), ('BTN_X', 0),
           ('BTN_A', 0), ('FINISH', 0)])


def frame_list():
    """[(group name, [drawing, ...], texels per pixel)]; a drawing = (draw(canvas, bank), canvas box). Frames are
    drawn at MHF's own anchor (0, 0): the module adds the layer's screen position."""
    box = (-64, -48, 288, 128)

    def anim(a, t, only=None):
        return (lambda c, b: c.anim(b, a, t, 0, 0, only), box)

    def sprite(s, f):
        return (lambda c, b: c.sprite(b, s, f, 0, 0), box)

    groups = [
        ('FRAME', [anim(0x40, 30, 0)], 2),                    # the gauge's frame (sprite 0xb1[0])
        ('FILL', [anim(0x40, 30, 1)], 2),                     # the fill at 100 %: the module narrows it
        ('DIVIDERS', [anim(0x40, 30, 2)], 2),
        ('REPEL', [sprite(0xb1, 1)], 2),                      # blue horseshoe over the frame's grey one
        ('ATTRACT', [sprite(0xb1, 2)], 2),                    # red
        ('SPEND', [anim(0x41, t) for t in range(31)], 2),     # bars spent (MS+0x7e)
        ('SEG', [anim(0x45, 0)], 2),                          # a full bar
        ('FLASH', [anim(0x42, t) for t in range(21)], 2),     # a bar filled (MS+0x7f)
    ]
    for name, charge, active in (('CUT', 0x47, 0x3f), ('IMP', 0x46, 0x3e)):
        groups += [(name + '_LOW', [anim(charge, 0)], 2), (name + '_MID', [anim(charge, 1)], 2),
                   (name + '_READY', [anim(charge, t) for t in range(2, 37)], 2),
                   (name + '_ACTIVE', [anim(active, t) for t in range(13)], 2),
                   (name + '_LOCK', [anim(charge, 37)], 2)]
    groups += [
        ('PIN_BAR', [sprite(0xb5, 0)], 2),
        ('PIN_BLUE', [anim(0x43, t) for t in range(11)], 2),  # the slider, head blue; t = ticks since a press
        ('PIN_RED', [anim(0x44, t) for t in range(11)], 2),   # head red
        ('FINISH', [(lambda t: (lambda c, b: c.anim(b, 0x48, t, 0, 0), (-128, -80, 256, 160)))(t)
                    for t in range(25)], 1),
    ]
    return groups


def crop(canvas, scale):
    """the canvas's drawn part: -> (x, y, w, h in screen px, RGBA texels), even screen px at 1 texel per px; None when
    nothing shows"""
    img = canvas.straight()
    ys, xs = np.nonzero(img[..., 3])
    if not len(xs): return None
    align = 1 if scale == 2 else 2
    left = int(xs.min()) // scale // align * align
    top = int(ys.min()) // scale // align * align
    right = -(-(int(xs.max()) + 1) // scale)
    bottom = -(-(int(ys.max()) + 1) // scale)
    right = -(-right // align) * align
    bottom = -(-bottom // align) * align
    return (canvas.x0 + left, canvas.y0 + top, right - left, bottom - top,
            img[top * scale:bottom * scale, left * scale:right * scale])


def bleed(img, rounds=6):
    """colour (not alpha) spread into transparent texels, so filtering and block compression do not darken edges"""
    rgb = img[..., :3].astype(np.float32)
    known = img[..., 3] > 0
    for _ in range(rounds):
        total, count = np.zeros_like(rgb), np.zeros(known.shape, np.float32)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            k = np.roll(known, (dy, dx), (0, 1))
            total += np.roll(rgb, (dy, dx), (0, 1)) * k[..., None]
            count += k
        grow = ~known & (count > 0)
        rgb[grow] = total[grow] / count[grow][:, None]
        known = known | grow
    out = img.copy()
    out[..., :3] = np.round(rgb).astype(np.uint8)
    return out


def pack(pieces, gap=4):
    """shelf-pack [(key, RGBA)] -> (atlas, {key: (x, y)}); positions and sizes stay even"""
    atlas = np.zeros((ATLAS_H, ATLAS_W, 4), np.uint8)
    at, x, y, row = {}, 0, 0, 0
    for key, img in sorted(pieces, key=lambda p: (-p[1].shape[0], -p[1].shape[1], p[0])):
        h, w = img.shape[:2]
        if w % 2 or h % 2 or w > ATLAS_W: raise SystemExit('HUD piece %dx%d' % (w, h))
        if x + w > ATLAS_W: x, y, row = 0, y + row + gap, 0
        if y + h > ATLAS_H: raise SystemExit('HUD atlas full')
        atlas[y:y + h, x:x + w] = img
        at[key] = (x, y)
        x += w + gap
        row = max(row, h)
    return atlas, at, y + row


def render_frames(bank, art, buttons):
    """-> (atlas RGBA, [(u, v, uw, vh in layout units, x, y, w, h in px)], {group: (first index, count)}, report)"""
    pieces, frames, groups, seen = [], [], {}, {}

    def add(img):
        key = (img.shape, img.tobytes())
        if key not in seen:
            seen[key] = len(pieces)
            pieces.append((len(pieces), img))
        return seen[key]

    for name, drawings, scale in frame_list():
        groups[name] = (len(frames), len(drawings))
        for draw, box in drawings:
            canvas = mhfhud.Canvas(art, box[0], box[1], box[2], box[3], scale)
            draw(canvas, bank)
            piece = crop(canvas, scale)
            if piece is None:
                frames.append((None, 0, 0, 0, 0))
                continue
            x, y, w, h, img = piece
            frames.append((add(img), x, y, w, h))

    def single(name, img, w, h):
        groups[name] = (len(frames), 1)
        frames.append((add(img), 0, 0, w, h))

    twice = lambda a: np.repeat(np.repeat(a, 2, 0), 2, 1)
    # the shimmer's source strip (u 165..243, v 223..235; 0x10339d43): the module takes 21 x 12 of it per tick
    single('SHIMMER', twice(art[223:235, 165:243]), 21, 12)
    single('WHITE', np.full((16, 16, 4), 255, np.uint8), 8, 8)
    for name, (u0, v0, u1, v1) in sorted(GU_BUTTONS.items()):
        single(name, twice(buttons[v0:v1, u0:u1]), u1 - u0, v1 - v0)

    atlas, at, used = pack([(k, img) for k, img in pieces])
    table = []
    for key, x, y, w, h in frames:
        if key is None:
            table.append((0, 0, 0, 0, 0, 0, 0, 0))
            continue
        ph, pw = pieces[key][1].shape[:2]
        px, py = at[key]
        table.append((px // 2, py // 2, pw // 2, ph // 2, x, y, w, h))
    report = '%d frames, %d distinct, atlas %d of %d rows' % (len(frames), len(pieces), used, ATLAS_H)
    return bleed(atlas), table, groups, report


def layer_frames(groups):
    """each layer's first frame (the layout's initial values; the module sets them every tick)"""
    first = {'FRAME': 'FRAME', 'FILL': 'FILL', 'DIVIDERS': 'DIVIDERS', 'HORSESHOE': 'REPEL', 'SPEND': 'SPEND',
             'ICON_CUT': 'CUT_LOW', 'ICON_IMPACT': 'IMP_LOW', 'PIN_BAR': 'PIN_BAR', 'PIN_SLIDER': 'PIN_BLUE',
             'PIN_BOX': 'WHITE', 'BTN_X': 'BTN_X', 'BTN_A': 'BTN_A', 'FINISH': 'FINISH'}
    out = []
    for name, _ in LAYERS:
        group = first.get(name) or ('SEG' if name.startswith('SEG') else 'SHIMMER')
        out.append(groups[group][0])
    return out


def build_layout(base, table, groups):
    """GU's gauge layout (bytes) -> (the Magnet Spike's, the layers' instance indices within the element's tree)"""
    g = guilayout.Layout(base)
    ids = [struct.unpack_from('<I', g.part(58), 64 * i)[0] for i in range(g.H[28])]
    paths_ = [g.name(g.u32(58, 64 * i + 0x2c)) for i in range(g.H[28])]
    texture = 3
    if texture not in ids or 'HD_cmn_icon' not in paths_[ids.index(texture)] or g.texture_users(texture):
        raise SystemExit('HUD layout: texture entry 3 is not the unused icon entry: %r' % list(zip(ids, paths_)))
    anim = g.H[10] - 1                                         # the last animation (loader's count)
    a = g.animation(anim)
    if a[0] != 22 or a[3] + (a[1] & 0xffff) != g.H[12]:
        raise SystemExit('HUD layout: animation 22 does not end the instance table: %r' % a)
    template = g.H[12] - 1
    element = g.object_params(5)
    root = g.object_params(3)
    f32 = lambda w: struct.unpack_from('<f', g.part(68), w[1][4])[0]
    if struct.unpack_from('<i', g.part(68), element['AnimationId'][1][4])[0] != 22 or \
            (f32(root['PosX']), f32(root['PosY'])) != (8.0, 16.0):
        raise SystemExit('HUD layout: element 5 / its root are not as decoded')
    sprites = []
    for (name, additive), k in zip(LAYERS, layer_frames(groups)):
        u, v, uw, vh, x, y, w, h = table[k]
        sprites.append(('ms_' + name.lower(), {
            'PosX': 0.0, 'PosY': 0.0, 'Size': (float(w), float(h), 0.0, 0.0), 'Texture': texture,
            'mTextureRect': (float(u), float(v), float(u + uw), float(v + vh)),
            'VertexColor': (255.0, 255.0, 255.0, 255.0), 'Visible': 0, 'Tiling': 0,
            'BlendState': 5 if additive else 1}))          # 5 = BSAddAlpha (source alpha, one), 1 = BSBlendAlpha
    made = g.add_sprites(anim, template, sprites)
    for name, value in (('PosX', -8.0), ('PosY', -16.0)):  # the element's sprites then use screen coordinates
        g.set_param(element[name][0], 2, value)
    g.set_param(g.instance_params(template)['Size'][0], 4, (0.0, 0.0, 0.0, 0.0))   # GU's filled vials: not shown
    g.retarget_texture(texture, 'mhgu_de\\ms_hud', 'ms_hud', LAYOUT_W, LAYOUT_H)
    for other in ids:           # GU's other entries (only hidden sprites use them) name English-folder textures: point
        if other != texture:    # them at ours too, so the layout loads in every language
            g.set_texture_path(other, 'mhgu_de\\ms_hud')
    return g.build(), [i - a[3] for i in made]


def write_inc(path, table, groups, subs):
    lines = ['/* generated by weapons/magnet_spike/tools/mshud.py from MHF\'s HUD bank: do not edit */',
             '#define MS_HUD_LAYERS %d' % len(LAYERS),
             '#define MS_HUD_FIRST_SUB %d          /* the layers\' instances in element 5\'s tree */' % subs[0]]
    for n, (name, _) in enumerate(LAYERS):
        lines.append('#define HUDL_%s %d' % (name, n))
    for name, (first, count) in groups.items():
        lines.append('#define HUDF_%s %d' % (name, first))
        lines.append('#define HUDF_%s_N %d' % (name, count))
    for name, value in (('GAUGE', GAUGE), ('SEG', SEG), ('ICON', ICON), ('PIN_BAR', PIN_BAR), ('FINISH', FINISH),
                        ('BTN_X', BUTTONS[0]), ('BTN_A', BUTTONS[1])):
        lines.append('#define HUDP_%s_X %d' % (name, value[0]))
        lines.append('#define HUDP_%s_Y %d' % (name, value[1]))
    lines.append('#define HUDP_SHIMMER_Y %d' % SHIMMER_Y)
    for name, value in zip(('X', 'Y', 'W', 'H'), PIN_BOX):
        lines.append('#define HUDP_BOX_%s %d' % (name, value))
    lines.append('/* texture rectangle (layout units) and screen offset / size from the layer\'s anchor */')
    lines.append('static const struct ms_hudf { uint16_t u, v, uw, vh; int16_t x, y, w, h; } ms_hudf[%d] = {' % len(table))
    for row in table:
        lines.append('    {%d, %d, %d, %d, %d, %d, %d, %d},' % row)
    lines.append('};')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')


def build(romfs_dir=ROMFS_DIR, inc=INC):
    """the HUD's texture, layout and frame table -> a report; exits on any failed check"""
    arc = gu_arc(RomFS(paths.GU_ROMFS).read('/nativeNX/eng/arc/quest_eng.arc'))
    art = np.array(Image.open(MHF_ART).convert('RGBA'))
    if art.shape[:2] != (512, 256): raise SystemExit('mhf_90c_04.png: %r' % (art.shape,))
    if os.path.isfile(MHF_BANK):
        with open(MHF_BANK, 'rb') as f:
            bank_bytes = f.read()
    else:
        # Fallback for workspaces whose read-only dump junction predates beta.6:
        # read entry 20 directly from the unencrypted MHFZZ mhf_90c.bin.xbox container.
        ws_root = os.path.dirname(os.path.dirname(os.path.dirname(ROOT)))
        xbox = os.path.join(ws_root, 'MHFZZ',
                            'Monster Hunter Frontier - Full Game + Rain patch installed + English patch',
                            'dat', 'mhf_90c.bin.xbox')
        with open(xbox, 'rb') as f:
            raw = f.read()
        off, sz = struct.unpack_from('<II', raw, 4 + 20 * 8)
        bank_bytes = raw[off:off + sz]
    bank = mhfhud.Bank(bank_bytes)
    for a, dur in ((0x3e, 12), (0x3f, 12), (0x40, 30), (0x41, 30), (0x42, 20), (0x43, 10), (0x44, 10), (0x45, 0),
                   (0x46, 37), (0x47, 37), (0x48, 25)):
        if bank.duration(a) != dur: raise SystemExit('MHF HUD animation %#x lasts %d, not %d' % (a, bank.duration(a), dur))
    buttons = np.array(tex.decode(arc[FONT_PATH]), np.uint8)
    if buttons.shape[:2] != (256, 256): raise SystemExit('button font %r' % (buttons.shape,))
    atlas, table, groups, report = render_frames(bank, art, buttons)
    gui, subs = build_layout(arc[GAUGE_GUI], table, groups)
    if subs != list(range(subs[0], subs[0] + len(LAYERS))): raise SystemExit('HUD layers not consecutive')
    texture = tex.encode_gu(atlas, 'rgba8', mips=1)
    if not np.array_equal(np.asarray(tex.decode(texture)), atlas): raise SystemExit('ms_hud.tex does not decode back')
    os.makedirs(romfs_dir, exist_ok=True)
    with open(os.path.join(romfs_dir, 'ms_hud.tex'), 'wb') as f:
        f.write(texture)
    with open(os.path.join(romfs_dir, 'ms_hud.gui'), 'wb') as f:
        f.write(gui)
    write_inc(inc, table, groups, subs)
    return ('ms_hud.tex %dx%d RGBA8 (%s), ms_hud.gui %d bytes, %s' % (ATLAS_W, ATLAS_H, report, len(gui),
                                                                     os.path.basename(inc)))


# ---------------------------------------------------------------------------------------------------------- reticle
# MHF's aim reticle (notes/mechanics.md "MHF's reticle", C): 0x10339700 draws sprite 0xb6 of HUD context 4 (bank =
# dat/mhf_90c.bin entry 20, sprite table at +0x1c) at the screen centre, scale min(height / 720, 1). Its three frames
# are one cell (u 1, v 323, 46 x 46, origin -23 -23) of texture index 0 = texture ID 0x0b14 = mhf_90c entry 4 (the
# loader 0x1096ce81's table 0x11881658: entry 4 -> 0x0b14), i.e. dump/mhf/ui/mhf_90c_04.png, tinted by the cell's
# ARGB colour (0x113ecc60 multiplies it in): frame 0 repel possible 0xff0b99ff blue, 1 attract possible 0xffc62900
# red, 2 neither 0xffffffff white.
MHF_RETICLE = (1, 323, 47, 369)
MHF_RETICLE_RGB = ((0x0b, 0x99, 0xff), (0xc6, 0x29, 0x00), (0xff, 0xff, 0xff))
RETICLE_DIR = os.path.join(WEAPON, 'romfs', 'nativeNX', 'mhgu_de')
RETICLE_NAME = 'ms_reticle%d.tex'                     # the module's res_get("mhgu_de\\ms_reticleN")
SCOPE_GUI = 'eng\\GUI\\01_quest\\hud\\hud6_scope'
HUD01_PATH = 'eng\\GUI\\99_texture\\HD_hud01_BM_NOMIP'
DTI_TEXTURE, DTI_TEXTURESET = 0x1b6313a3, 0x4f7228fc  # cGUIObjTexture / cGUIObjTextureSet (CRC of the DTI names)


def scope_users(g):
    """hud6_scope (GUI v0x22715, header 72 x u32 H) -> (hud01 entry id, {user: [(u0, v0, u1, v1), ...]}) in the .gui's
    texel units (its entry says 256 x 512) for every instance that samples HD_hud01. Layout (C): instances 36 B at
    H[43] (count H[12]; +0x10 name, +0x14 DTI hash, +0x18 first param, +0x20 TextureSet block offset into H[70]),
    params 20 B at H[45] (+4 type, +0xc name, +0x10 value: type 7 Texture = int at H[68] + value = the entry id, type 4
    = 4 floats at H[69] + value), texture entries 64 B at H[58] (count H[28]; +0 id, +0x2c path), strings H[65].
    cGUIObjTexture draws mTextureRect; a cGUIObjTextureSet block = (count, first vertex, count rects) and draws quad r
    from the .gui's vertex buffer (file +0x120, H[36] bytes of 24-byte vertices x y z colour u v; the loader 0xb7f988
    copies it to the rGUI's buffer +0x80, the set's draw 0xa515f8 strips count * 6 - 2 vertices from its first) at
    vertices first + 6r .. + 3"""
    H = struct.unpack_from('<72I', g, 0)
    u32 = lambda o: struct.unpack_from('<I', g, o)[0]
    name = lambda o: g[H[65] + o:g.index(b'\0', H[65] + o)].decode('latin1')
    ent = {u32(H[58] + 64 * i): name(u32(H[58] + 64 * i + 0x2c)) for i in range(H[28])}
    hud01 = [i for i, p in ent.items() if p == HUD01_PATH]
    assert len(hud01) == 1, ent
    starts = sorted({u32(H[43] + 36 * i + 0x18) for i in range(H[12])} | {u32(H[47] + 36 * i + 0x1c)
                                                                          for i in range(H[17])} | {H[14]})
    vo, nv = u32(0x120), H[36] // H[71]
    vert = [struct.unpack_from('<3fI2f', g, vo + H[71] * i) for i in range(nv)]
    def samples_hud01(k):
        w = struct.unpack_from('<5I', g, H[45] + 20 * k)
        return name(w[3]) == 'Texture' and w[1] == 7 and struct.unpack_from('<i', g, H[68] + w[4])[0] == hud01[0]
    every = {k for k in range(H[14]) if samples_hud01(k)}  # every Texture param naming hud01 (instances, objects)
    seen, users = set(), {}
    for i in range(H[12]):
        b = H[43] + 36 * i
        first, kind = u32(b + 0x18), u32(b + 0x14)
        if kind not in (DTI_TEXTURE, DTI_TEXTURESET): continue    # roots / nulls / colour adjusts own no texture
        last = next(s for s in starts if s > first)
        ps = {}
        for k in range(first, last):
            w = struct.unpack_from('<5I', g, H[45] + 20 * k)
            ps[name(w[3])] = (w[1] & 0xff, w[4])
            if samples_hud01(k): seen.add(k)
        if ps.get('Texture', (0,))[0] != 7 or struct.unpack_from('<i', g, H[68] + ps['Texture'][1])[0] != hud01[0]:
            continue
        key = 'I%d %s' % (i, name(u32(b + 0x10)))
        if kind == DTI_TEXTURE:
            r = struct.unpack_from('<4f', g, H[69] + ps['mTextureRect'][1])
            users[key] = [(min(r[0], r[2]), min(r[1], r[3]), max(r[0], r[2]), max(r[1], r[3]))]
        elif kind == DTI_TEXTURESET:
            o = H[70] + u32(b + 0x20)
            cnt, v0 = struct.unpack_from('<II', g, o)
            assert v0 + 6 * cnt - 2 <= nv, key
            rects = []
            for r in range(cnt):
                q = vert[v0 + 6 * r:v0 + 6 * r + 4]
                rects.append((min(v[4] for v in q), min(v[5] for v in q), max(v[4] for v in q), max(v[5] for v in q)))
            users[key] = rects
            users[key + ' quads'] = [vert[v0 + 6 * r:v0 + 6 * r + 4] for r in range(cnt)]
    if seen != every: raise SystemExit('hud6_scope: hud01 Texture params outside the decoded users: %r' % (every - seen))
    return hud01[0], users


def reticle_quarter(k):
    """MHF's cell -> its top-left quarter at k texels per HUD unit, 23k x 23k RGBA (the HUD square x, y in [-23, 0]).
    MHF's art is mirror-symmetric about its column 22 and between its rows 22 / 23 (3 pixels differ by <= 21 / 255),
    so the four mirrored TextureSet quadrants rebuild it; the port centres column 22 on x = 0 (MHF's origin -23 puts
    it 0.5 px left of the centre: deviation, half a HUD unit)"""
    cell = np.array(Image.open(MHF_ART).convert('RGBA').crop(MHF_RETICLE))
    assert cell.shape[:2] == (46, 46)
    n = 23 * k
    t = (np.arange(n) + 0.5) / k - 23.0
    col = np.floor(t + 22.5).astype(int)
    row = np.floor(t + 23.0).astype(int)
    out = np.zeros((n, n, 4), np.uint8)
    ok_c, ok_r = col >= 0, row >= 0
    out[np.ix_(ok_r, ok_c)] = cell[np.ix_(row[ok_r], col[ok_c])]
    return out


def build_reticle(out_dir=RETICLE_DIR):
    """three copies of the live HD_hud01 (the HD UI mod's when installed, else GU's): TextureSet TexS_scope's four
    quadrants (UV (0, 32)-(240, 272), mirrored about the screen centre = texel (240, 272); the only centred geometry
    of element 0, the tree GU's scope widget shows for class 5) carry MHF's reticle quarter in its centre corner in
    frame N's colour; everything else is empty: the copies are bound only while the local class-5 hunter aims, so
    GU's arrows, bars, ring, zoom gauge and crosshairs (every other user of the entry) vanish then, as in MHF. The
    reticle corner stays 1 texel away from every other user's rect (none of them samples it). Returns the report;
    exits on a failed check"""
    if os.path.exists(HDUI_QUEST):
        src, arc = 'HD UI v4', gu_arc(open(HDUI_QUEST, 'rb').read())
    else:
        src, arc = 'GU', gu_arc(RomFS(paths.GU_ROMFS).read('/nativeNX/eng/arc/quest_eng.arc'))
    g = arc[SCOPE_GUI]
    hid, users = scope_users(g)
    base = np.array(tex.decode(arc[HUD01_PATH]), np.uint8)
    Hh, Ww = base.shape[:2]
    ents = struct.unpack_from('<I', g, 4 * 58)[0]
    e = next(ents + 64 * i for i in range(struct.unpack_from('<I', g, 4 * 28)[0])
             if struct.unpack_from('<I', g, ents + 64 * i)[0] == hid)
    gw, gh = struct.unpack_from('<HH', g, e + 0xc)
    k = Ww // gw
    if k * gw != Ww or k * gh != Hh: raise SystemExit('reticle: HD_hud01 %dx%d is no multiple of the .gui\'s %dx%d'
                                                       % (Ww, Hh, gw, gh))
    scope = users.pop('I1 TexS_scope quads')
    rects = users.pop('I1 TexS_scope')
    quads = rects[:4]
    if any(q != (0.0, 32.0, 240.0, 272.0) for q in quads) or [(v[0], v[1]) for v in scope[0]] != \
            [(-240.0, -240.0), (0.0, -240.0), (-240.0, 0.0), (0.0, 0.0)]:
        raise SystemExit('reticle: TexS_scope quadrants are not the decoded (0, 32)-(240, 272): %r' % quads)
    others = {n: rs for n, rs in users.items() if not n.endswith(' quads')}
    others['I1 TexS_scope bars'] = rects[4:]
    keep = np.zeros((Hh, Ww), bool)                   # every other user's texels, 1 texel around them
    for rs in others.values():
        for u0, v0, u1, v1 in rs:
            keep[max(0, int(np.floor(v0 * k)) - 1):int(np.ceil(v1 * k)) + 1,
                 max(0, int(np.floor(u0 * k)) - 1):int(np.ceil(u1 * k)) + 1] = True
    q0 = (0 * k, 32 * k, 240 * k, 272 * k)
    region = np.zeros((Hh, Ww), bool)
    region[q0[1]:q0[3] + 1, q0[0]:q0[2] + 1] = True    # the quadrant's UV + the 1-texel edge padding
    quarter = reticle_quarter(k)
    n = quarter.shape[0]
    cx, cy = 240 * k, 272 * k                         # the texel corner drawn at the screen centre
    pad = np.zeros((n + 1, n + 1, 4), np.uint8)       # one texel past the corner (u 240 / v 272) for the bilinear
    pad[:n, :n] = quarter                             # edge: the mirror of the last texel is itself
    pad[n, :n] = quarter[n - 1]
    pad[:n, n] = quarter[:, n - 1]
    pad[n, n] = quarter[n - 1, n - 1]
    paint = np.zeros((Hh, Ww), bool)
    paint[cy - n:cy + 1, cx - n:cx + 1] = True
    if (paint & keep).any(): raise SystemExit('reticle: the painted corner touches another user of hud01')
    if cy + 1 > Hh or cx + 1 > Ww: raise SystemExit('reticle: the painted corner is outside the atlas')
    if (paint & ~region).any(): raise SystemExit('reticle: the painted corner leaves TexS_scope\'s quadrant')
    os.makedirs(out_dir, exist_ok=True)
    outs = []
    for f, rgb in enumerate(MHF_RETICLE_RGB):
        img = np.zeros_like(base)                     # every other hud01 user blanked: the copy is bound only
        art = pad.astype(np.float32)                  # while the local class-5 hunter aims (MHF: the reticle alone)
        art[..., :3] *= np.array(rgb, np.float32) / 255.0
        img[cy - n:cy + 1, cx - n:cx + 1] = np.round(art).astype(np.uint8)
        used = (img != 0).any(-1)
        if (used & ~paint).any(): raise SystemExit('reticle %d: texels outside the reticle corner are not empty' % f)
        if (used & keep).any(): raise SystemExit('reticle %d: another user of hud01 would sample the reticle' % f)
        sim = render_quadrants(img, scope, k, k)
        want = mhf_square(k, rgb)
        err = np.abs(sim.astype(int) - want.astype(int))[..., 3].max()
        if err > 32: raise SystemExit('reticle %d: the quadrants do not rebuild MHF\'s reticle (alpha err %d)' % (f, err))
        path = os.path.join(out_dir, RETICLE_NAME % f)
        with open(path, 'wb') as fh:
            fh.write(tex.encode_gu(img, 'bc3', mips=1))
        outs.append('%s %d KB' % (os.path.basename(path), os.path.getsize(path) // 1024))
    return ('%s: %dx%d (HD_hud01\'s size, %s; entry id %d, .gui %dx%d, x%d); MHF cell %r -> 46 x 46 HUD units at the '
            'centre (TexS_scope corner texel (%d, %d)); blanked (GU art gone while aiming): TexS_scope ring + bars, %s; '
            'kept GU: none on this entry (TexS_align = hud00, Txt_No = custom_pnl2: other entries, not swapped)' % (
                ', '.join(outs), Ww, Hh, src, hid, gw, gh, k, MHF_RETICLE, cx, cy,
                ', '.join(sorted(n.split(' ', 1)[1] + '(' + n.split(' ', 1)[0] + ')' for n in others
                                 if n != 'I1 TexS_scope bars'))))


def render_quadrants(img, quads, k, px, half=30):
    """the four TexS_scope quads drawn (nearest) from img (k texels per .gui texel) over the HUD square
    [-half, half)^2 at px pixels per HUD unit"""
    n = 2 * half * px
    t = (np.arange(n) + 0.5) / px - half
    X, Y = np.meshgrid(t, t)
    out = np.zeros((n, n, 4), np.uint8)
    for q in quads[:4]:
        (x0, y0), (x1, _), (_, y2) = (q[0][0], q[0][1]), (q[1][0], q[1][1]), (q[2][0], q[2][1])
        u0, v0, u1, v2 = q[0][4], q[0][5], q[1][4], q[2][5]
        m = (np.minimum(x0, x1) <= X) & (X < np.maximum(x0, x1)) & (np.minimum(y0, y2) <= Y) & (Y < np.maximum(y0, y2))
        U = u0 + (X - x0) / (x1 - x0) * (u1 - u0)
        V = v0 + (Y - y0) / (y2 - y0) * (v2 - v0)
        ui = np.clip(np.floor(U * k).astype(int), 0, img.shape[1] - 1)
        vi = np.clip(np.floor(V * k).astype(int), 0, img.shape[0] - 1)
        out[m] = img[vi[m], ui[m]]
    return out


def mhf_square(k, rgb, half=30):
    """MHF's reticle as the port shows it (column 22 centred) over the same square"""
    cell = np.array(Image.open(MHF_ART).convert('RGBA').crop(MHF_RETICLE)).astype(np.float32)
    cell[..., :3] *= np.array(rgb, np.float32) / 255.0
    n = 2 * half * k
    t = (np.arange(n) + 0.5) / k
    col = np.floor(t - half + 22.5).astype(int)
    row = np.floor(t - half + 23.0).astype(int)
    out = np.zeros((n, n, 4), np.uint8)
    okc, okr = (col >= 0) & (col < 46), (row >= 0) & (row < 46)
    out[np.ix_(okr, okc)] = np.round(cell[np.ix_(row[okr], col[okc])]).astype(np.uint8)
    return out


if __name__ == '__main__':
    if sys.argv[1:2] == ['reticle']:
        print(build_reticle(*sys.argv[2:3]))
    else:
        print(build())
