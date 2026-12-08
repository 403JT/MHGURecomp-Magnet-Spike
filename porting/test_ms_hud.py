"""Compiled regression: MHF's Magnet Spike HUD (beta 6). Runs the real ms_hud.c and the HUD events of ms_act.c as ARM
under Unicorn against a synthetic gauge widget / GUI, and checks every layer's frame, place, size, tint and
visibility against MHF's rules (notes/mechanics.md "The HUD").
"""
import json
import math
import re
import struct

from unicorn import arm_const as A

from build_module import HERE, OUT, MS, UPMOD, run, symbols
from test_runtime import BASE, PLAYER, HEAP
from test_pin_magnet import Magnet, MON, REC, VT

EXPORTS = ['ms_hud_c', 'ms_hud_load_c', 'test_reset', 'test_set', 'test_get', 'test_gauge', 'test_hud_tick',
           'test_hud_set', 'test_hud_get', 'test_qte', 'test_pin_hold', 'test_pin_tick', 'test_marker_on',
           'test_resource', 'test_resource_calls', 'test_pin_start']
WIDGET, RES, GUI, ARR, ELEMS, TREE, INSTS = (HEAP + 0x300000 + k for k in (0, 0x1000, 0x2000, 0x3000, 0x4000,
                                                                           0x8000, 0x10000))
PLAYBACK, ANIM_REC = HEAP + 0x2f0a00, HEAP + 0x2f0b00
MGR_PTR, MGR, INFO, REGS = HEAP + 0x2f0000, HEAP + 0x2f0100, HEAP + 0x2f0200, HEAP + 0x2f0800
STUB_SIZE, STUB_SETRES, STUB_DRAWN = BASE + 0x2000000, BASE + 0x2000010, BASE + 0x2000020
WIDGET_VT, TEXTURE_VT = BASE + 0x1777e5c, BASE + 0x178fcc8
WHITE, GREY = 0xffffffff, 0xff808080


def compile_test():
    folder = OUT / 'regression'
    folder.mkdir(parents=True, exist_ok=True)
    flags = ['--target=armv7a-none-eabihf', '-mcpu=cortex-a57', '-marm', '-mfloat-abi=hard', '-ffreestanding',
             '-fno-builtin', '-nostdlib', '-O2', '-ffunction-sections', '-fdata-sections', '-fno-unwind-tables',
             '-fno-asynchronous-unwind-tables', '-DMS_RECOMP', '-I', MS / 'module', '-I', MS / 'gen', '-I', UPMOD,
             '-I', OUT, '-I', HERE / 'tests']
    objects = []
    for source, name in ((HERE / 'tests/hud_harness.c', 'hud-harness.o'), (MS / 'module/ms_hud.c', 'hud-module.o')):
        run('clang', *flags, '-c', source, '-o', folder / name)
        objects.append(folder / name)
    elf = folder / 'hud.elf'
    run('ld.lld', '-m', 'armelf_linux_eabi', '-static', '--gc-sections', '--image-base=0x10000', '-e', EXPORTS[0],
        *[v for n in EXPORTS for v in ('-u', n)], '-o', elf, *objects)
    data = elf.read_bytes()
    return data, symbols(data)


def draw_counts(gui):
    """{animation id: ((drawable, animated) counts in its record, the same counted from its instances)}.
    The engine sizes each sprite tree's draw list from the record (cGUIObjRoot 0xa49b28): too small a count overflows
    it and froze the game at quest end"""
    H = struct.unpack_from('<72I', gui, 0)
    not_drawn = {0x1c403258, 0x2f7f374c}                       # cGUIObjRoot, cGUIObjNull
    out = {}
    for i in range(H[10]):                                     # the loader's animation count (0xb800fc)
        aid, count, _, drawn, animated, first = struct.unpack_from('<IHHHHI', gui, H[41] + 24 * i)
        if not count or first + count > H[12]:
            continue
        words = [struct.unpack_from('<9I', gui, H[43] + 36 * k) for k in range(first, first + count)]
        out[aid] = ((drawn, animated),
                    (sum(w[5] not in not_drawn for w in words), sum(w[1] >> 8 & 255 for w in words)))
    return out


def hud_table():
    text = (MS / 'gen/ms_hud.inc').read_text(encoding='utf-8')
    d = {k: int(v) for k, v in re.findall(r'^#define (\w+) (-?\d+)', text, re.M)}
    rows = [tuple(int(x) for x in m.split(','))
            for m in re.findall(r'^\s*\{([-\d, ]+)\},$', text, re.M)]
    return d, rows


class Hud(Magnet):
    def __init__(self, binary):
        super().__init__(binary)
        self.d, self.frames = hud_table()
        self.local, self.drawn, self.setres, self.released, self.hidden = PLAYER, 1, [], [], []
        w = self.w32
        w(BASE + 0x1838d80, MGR_PTR)
        w(MGR_PTR, MGR)
        w(PLAYER + 0x13c4, INFO)
        self.uc.mem_write(INFO + 0x4d4, b'\x05')
        w(VT + 0x178, STUB_DRAWN)
        w(WIDGET, WIDGET_VT)
        w(WIDGET_VT + 0x2c, STUB_SETRES)
        self.layout('mhgu_de\\ms_hud')
        w(WIDGET + 0x24, GUI)
        w(GUI + 0x298, 6)
        w(GUI + 0xf8, ARR)
        for k in range(6):
            w(ARR + 4 * k, ELEMS + 0x200 * k)
        w(ELEMS + 0x200 * 3 + 0x54, 3)
        w(ELEMS + 0x200 * 5 + 0xd8, TREE)
        w(ELEMS + 0x200 * 5 + 0xdc, PLAYBACK)                    # element 5's tree -> animation record
        w(PLAYBACK + 0x9c, ANIM_REC)
        self.w16(ANIM_REC + 4, self.d['MS_HUD_FIRST_SUB'] + self.d['MS_HUD_LAYERS'])
        w(TEXTURE_VT + 0x70, STUB_SIZE)
        n = self.d['MS_HUD_FIRST_SUB'] + self.d['MS_HUD_LAYERS']
        for i in range(n):
            w(TREE + 4 * i, INSTS + 0x200 * i)
            w(INSTS + 0x200 * i, TEXTURE_VT if i >= 1 else 0)
        # the resource the load hook finds
        self.res_new = HEAP + 0x2f0400
        w(self.res_new + 0x64, 1)

    def layout(self, path):
        self.uc.mem_write(RES, bytes(0x100))
        self.uc.mem_write(RES + 8, path.encode() + b'\0')           # cResource's path (getPath 0x8875f0)
        self.w32(WIDGET + 4, RES)

    def engine(self, u, address, size, arg):
        off = address - BASE
        r = lambda n: u.reg_read(A.UC_ARM_REG_R0 + n)
        flt = lambda reg: struct.unpack('<f', struct.pack('<I', u.reg_read(reg)))[0]
        if off == 0x276278:
            u.reg_write(A.UC_ARM_REG_R0, self.local)
        elif address == STUB_DRAWN:
            u.reg_write(A.UC_ARM_REG_R0, self.drawn)
        elif address == STUB_SETRES:
            self.setres.append((r(0), r(1)))
        elif off == 0x887660:
            self.released.append(r(0))
        elif off == 0x54533c:
            obj = struct.unpack('<I', u.mem_read(ARR + 4 * r(1), 4))[0]
            flags = struct.unpack('<I', u.mem_read(obj + 0x54, 4))[0]
            self.w32(obj + 0x54, (flags & ~3) | (3 if r(2) else 0))
            self.hidden.append((r(1), r(2)))
        elif off == 0xa47950:                       # a sprite's Visible property: bit 0 of its flags
            if not INSTS <= r(0) < INSTS + 0x200 * 64:
                raise AssertionError('sprite visibility set on %x, not a sprite' % r(0))
            flags = struct.unpack('<I', u.mem_read(r(0) + 0x54, 4))[0]
            self.w32(r(0) + 0x54, (flags & ~1) | (r(1) & 1))
        elif off in (0xa4ab2c, 0xa4ab58):
            u.mem_write(r(0) + (0x80 if off == 0xa4ab2c else 0x84), struct.pack('<I', u.reg_read(A.UC_ARM_REG_S0)))
        elif address == STUB_SIZE:
            u.mem_write(r(0) + 0xb4, bytes(u.mem_read(r(1), 8)))
        elif off == 0xa4fb58:
            u.mem_write(r(0) + 0x10c, bytes(u.mem_read(r(1), 16)))
        elif off in (0xa4dd10, 0xa4dd54, 0xa4dd98, 0xa4dddc):
            k = (0xa4dd10, 0xa4dd54, 0xa4dd98, 0xa4dddc).index(off)
            u.mem_write(r(0) + 0xa4 + 4 * k, bytes(u.mem_read(r(1), 4)))
        elif off == 0x13efde8:
            v = math.sin(flt(A.UC_ARM_REG_S0))
            u.reg_write(A.UC_ARM_REG_S0, struct.unpack('<I', struct.pack('<f', v))[0])
        else:
            return super().engine(u, address, size, arg)
        u.reg_write(A.UC_ARM_REG_PC, u.reg_read(A.UC_ARM_REG_LR))

    # ------------------------------------------------------------------------------------------------ helpers
    def set(self, field, value):
        self.call('test_set', PLAYER, field, value)

    def hud(self, field, ticks):
        self.call('test_hud_set', PLAYER, field, int(ticks * 2))

    def timer(self, field):
        return self.signed(self.call('test_hud_get', PLAYER, field)) / 2

    def reset(self):
        self.call('test_reset', PLAYER)
        self.w16(PLAYER + 0x2506, 0x10)
        self.w16(PLAYER + 0x250a, 0)
        self.local, self.drawn = PLAYER, 1
        self.w32(ELEMS + 0x200 * 3 + 0x54, 3)
        for i in range(self.d['MS_HUD_LAYERS']):
            at = self.inst(i)
            self.uc.mem_write(at + 0x54, bytes(4))
        self.w32(PLAYER + 0x40, 0)
        self.w32(PLAYER + 0x44, 0)
        self.w32(PLAYER + 0x48, 0)

    def inst(self, layer):
        return INSTS + 0x200 * (self.d['MS_HUD_FIRST_SUB'] + layer)

    def update(self):
        self.hidden = []
        self.w32(REGS, WIDGET)
        return self.call('ms_hud_c', REGS)

    def layers(self):
        out = []
        for i in range(self.d['MS_HUD_LAYERS']):
            raw = bytes(self.uc.mem_read(self.inst(i), 0x120))
            flags = struct.unpack_from('<I', raw, 0x54)[0]
            x, y = struct.unpack_from('<2f', raw, 0x80)
            w, h = struct.unpack_from('<2f', raw, 0xb4)
            rect = struct.unpack_from('<4f', raw, 0x10c)
            colours = struct.unpack_from('<4I', raw, 0xa4)
            out.append({'shown': flags & 1 == 1, 'pos': (x, y), 'size': (w, h), 'rect': rect, 'colours': colours})
        return out

    def shown_as(self, layer, frame, anchor, colour=WHITE):
        """the layer shows table frame `frame` at its anchor in `colour`"""
        s = self.layers()[layer]
        u, v, uw, vh, x, y, w, h = self.frames[frame]
        return (s['shown'] and s['pos'] == (anchor[0] + x, anchor[1] + y) and s['size'] == (w, h)
                and s['rect'] == (u, v, u + uw, v + vh) and s['colours'] == (colour,) * 4)

    def shown(self):
        return {i for i, s in enumerate(self.layers()) if s['shown']}


def main():
    binary = compile_test()
    e = Hud(binary)
    d = e.d
    checks = {}

    def check(name, ok):
        checks[name] = bool(ok)

    # ------------------------------------------------------------------------------------- the layout file
    counts = draw_counts((MS / 'romfs/nativeNX/mhgu_de/ms_hud.gui').read_bytes())
    check('layout_draw_lists_fit_their_sprites', counts and all(rec == real for rec, real in counts.values()))
    check('layout_layers_in_element_5', counts.get(22) == ((d['MS_HUD_LAYERS'] + 1, 0),) * 2)  # + GU's filled vials

    gauge = (d['HUDP_GAUGE_X'], d['HUDP_GAUGE_Y'])
    seg = lambda i: (d['HUDP_SEG_X'] + 24 * i, d['HUDP_SEG_Y'])
    icon = lambda m: (d['HUDP_ICON_X'] + 36 * m, d['HUDP_ICON_Y'])
    L = lambda n: d['HUDL_' + n]
    F = lambda n: d['HUDF_' + n]
    base = {L('FRAME'), L('DIVIDERS'), L('ICON_CUT'), L('ICON_IMPACT')}

    # ------------------------------------------------------------------------------------- the layout load
    def load(widget=WIDGET, res=None):
        e.setres, e.released = [], []
        e.call('test_resource', e.res_new if res is None else res)
        e.w32(REGS, widget)
        e.w32(REGS + 4, 0x1234)
        return e.call('ms_hud_load_c', REGS)

    check('load_replaces_for_magnet_spike', load() == 1 and e.setres == [(WIDGET, e.res_new)] and
          e.released == [e.res_new] and e.call('test_resource_calls') == 1 and
          struct.unpack('<I', e.uc.mem_read(REGS, 4))[0] == 0)
    e.uc.mem_write(INFO + 0x4d4, b'\x0d')
    check('load_keeps_charge_blade', load() == 0 and not e.setres and e.call('test_resource_calls') == 0)
    e.uc.mem_write(INFO + 0x4d4, b'\x05')
    other = HEAP + 0x2f0600
    e.w32(other, BASE + 0x1700000)
    check('load_ignores_other_widgets', load(other) == 0 and e.call('test_resource_calls') == 0)
    e.local = 0
    check('load_without_hunter', load() == 0 and not e.setres)
    e.local = PLAYER
    check('load_missing_file_keeps_gu', load(res=0) == 0 and not e.setres)
    empty = HEAP + 0x2f0700
    e.w32(empty + 0x64, 0)
    check('load_unloaded_file_keeps_gu', load(res=empty) == 0 and not e.setres and e.released == [empty])

    # ------------------------------------------------------------------------------------- the update gate
    e.reset()
    e.layout('eng\\GUI\\01_quest\\hud\\hud14_chargeAx')
    e.uc.mem_write(INFO + 0x4d4, b'\x0e')
    check('charge_blade_runs_gu_update', e.update() == 0 and not e.shown() and not e.hidden)
    e.uc.mem_write(INFO + 0x4d4, b'\x05')
    check('magnet_spike_without_layout_hides_gauge', e.update() == 1 and not e.shown() and
          set(e.hidden) == {(0, 0), (1, 0), (2, 0), (4, 0), (5, 0)})
    e.layout('mhgu_de\\ms_hud')
    check('our_layout_replaces_update', e.update() == 1)
    check('gu_elements_hidden', {k for k, on in e.hidden if not on} == {0, 1, 2, 4} and (5, 1) in e.hidden)
    e.local = HEAP + 0x2f0900                        # a hunter without a Magnet Spike state
    e.update()
    check('no_state_hides_all', not e.shown())
    e.local = PLAYER
    e.w32(ELEMS + 0x200 * 3 + 0x54, 0)               # GU hides the HUD through the root element
    e.update()
    check('hidden_root_hides_all', not e.shown() and (5, 0) in e.hidden)

    e.reset()
    n = d['MS_HUD_FIRST_SUB'] + d['MS_HUD_LAYERS']
    e.w16(ANIM_REC + 4, n - 1)                       # a layout with fewer sprites than the module draws
    check('short_sprite_tree_left_alone', e.update() == 1 and not e.shown() and not e.hidden)
    e.w16(ANIM_REC + 4, n)

    # ------------------------------------------------------------------------------------- gauge
    e.reset()
    e.update()
    check('empty_gauge_layers', e.shown() == base)
    check('frame_and_dividers_placed', e.shown_as(L('FRAME'), F('FRAME'), gauge) and
          e.shown_as(L('DIVIDERS'), F('DIVIDERS'), gauge))
    check('icons_charging_low', e.shown_as(L('ICON_CUT'), F('CUT_LOW'), icon(0)) and
          e.shown_as(L('ICON_IMPACT'), F('IMP_LOW'), icon(1), GREY))
    fill = e.frames[F('FILL')]
    widths = []
    for g in (1, 800, 5000, 10000):
        e.reset()
        e.set(8, g)
        e.update()
        s = e.layers()[L('FILL')]
        widths.append(s['size'][0] if s['shown'] else 0)
    check('fill_width_follows_gauge', widths == [(fill[6] * g + 5000) // 10000 for g in (1, 800, 5000, 10000)]
          and widths[-1] == 118)
    e.reset()
    e.set(8, 5000)
    e.hud(0, 0)
    e.update()
    check('two_full_bars', e.shown() == base | {L('FILL'), L('SEG0'), L('SEG1')} and
          all(e.shown_as(L('SEG%d' % i), F('SEG'), seg(i)) for i in range(2)))
    shimmer = []
    for clock in range(47):
        e.reset()
        e.set(8, 2000)
        e.hud(0, clock)
        e.update()
        s = e.layers()[L('SHIMMER0')]
        if s['shown']:
            shimmer.append((clock, s['rect'][0], s['pos'], s['size']))
    f = e.frames[F('SHIMMER')]
    check('shimmer_sweep', [c for c, *_ in shimmer] == list(range(1, 16)) and
          all(u == f[0] + (3330 - 57 * c) // 15 - 165 and p == (seg(0)[0], d['HUDP_SHIMMER_Y']) and z == (21, 12)
              for c, u, p, z in shimmer) and shimmer[0][1] + 21 <= f[0] + f[2] and shimmer[-1][1] >= f[0])
    e.reset()
    e.set(8, 10000)
    for i in range(5):
        e.hud(2 + i, 1 + 5 * i)
    e.hud(0, 7)
    e.update()
    check('bar_flash_replaces_shimmer', all(e.shown_as(L('SEG%d' % i), F('FLASH') + 5 * i, seg(i)) for i in range(5))
          and not any(e.layers()[L('SHIMMER%d' % i)]['shown'] for i in range(5)))
    e.reset()
    e.set(8, 3000)
    e.hud(1, 1 + 12)
    e.update()
    check('spend_flash_frame', e.shown_as(L('SPEND'), F('SPEND') + 12, gauge))

    # ------------------------------------------------------------------------------------- horseshoe
    ranges = {}
    for dist in (None, 500, 1399, 1400, 2000, 3999, 4000, 6000):
        e.reset()
        if dist is not None:
            e.uc.mem_write(REC + 0x40, struct.pack('<3f', dist, -300, 0))
            e.call('test_marker_on', PLAYER, MON)
        e.update()
        s = e.layers()[L('HORSESHOE')]
        ranges[dist] = ('repel' if e.shown_as(L('HORSESHOE'), F('REPEL'), gauge) else
                        'attract' if e.shown_as(L('HORSESHOE'), F('ATTRACT'), gauge) else
                        'none' if not s['shown'] else '?')
    check('horseshoe_ranges', ranges == {None: 'none', 500: 'repel', 1399: 'repel', 1400: 'none', 2000: 'attract',
                                         3999: 'attract', 4000: 'none', 6000: 'none'})

    # ------------------------------------------------------------------------------------- Magnetise icons
    def icon_state(mode, mag, value, clock, drawn=1):
        e.reset()
        e.set(0, mode)
        e.set(1, mag[0]); e.set(2, mag[1])
        e.set(3, value[0]); e.set(4, value[1])
        e.hud(0, clock)
        e.drawn = drawn
        e.update()
    icon_state(0, (0, 0), (499, 500), 0)
    check('icons_half', e.shown_as(L('ICON_CUT'), F('CUT_LOW'), icon(0)) and
          e.shown_as(L('ICON_IMPACT'), F('IMP_MID'), icon(1), GREY))
    icon_state(1, (0, 0), (1000, 999), 40)
    check('icons_ready_loop', e.shown_as(L('ICON_CUT'), F('CUT_READY') + 40 % 35, icon(0), GREY) and
          e.shown_as(L('ICON_IMPACT'), F('IMP_MID'), icon(1)))
    icon_state(0, (1, 2), (700, 300), 29)
    check('icons_active_and_lockout', e.shown_as(L('ICON_CUT'), F('CUT_ACTIVE') + 29 % 13, icon(0)) and
          e.shown_as(L('ICON_IMPACT'), F('IMP_LOCK'), icon(1), GREY))
    icon_state(1, (2, 1), (0, 0), 5, drawn=0)
    check('icons_sheathed_grey', e.shown_as(L('ICON_CUT'), F('CUT_LOCK'), icon(0), GREY) and
          e.shown_as(L('ICON_IMPACT'), F('IMP_ACTIVE') + 5, icon(1), GREY))

    # ------------------------------------------------------------------------------------- the pin struggle
    pin = {L('PIN_BAR'), L('PIN_SLIDER'), L('PIN_BOX'), L('BTN_X'), L('BTN_A')}
    bar = (d['HUDP_PIN_BAR_X'], d['HUDP_PIN_BAR_Y'])
    box = (d['HUDP_BOX_X'], d['HUDP_BOX_Y'], d['HUDP_BOX_W'], d['HUDP_BOX_H'])
    results = []
    for no in (98, 99, 105, 11):
        e.reset()
        e.set(7, MON)
        e.w16(PLAYER + 0x250a, no)
        e.update()
        results.append(e.shown() & pin)
    check('pin_hud_only_in_struggle', results == [pin, pin, set(), set()])
    e.reset()
    e.w16(PLAYER + 0x250a, 99)
    e.update()
    check('pin_hud_needs_monster', not e.shown() & pin)
    slider = []
    for qte in (0, 35, 52, 52.5, 70, 90):
        e.reset()
        e.set(7, MON)
        e.w16(PLAYER + 0x250a, 99)
        e.call('test_qte', PLAYER, int(qte * 2))
        e.update()
        done = min(qte / 70, 1)
        frame = F('PIN_RED') if done >= 0.75 else F('PIN_BLUE')
        slider.append(e.shown_as(L('PIN_SLIDER'), frame, (bar[0] + int(done * 122), bar[1] + 1)))
    check('pin_slider_moves_and_turns_red', all(slider))
    e.reset()
    e.set(7, MON)
    e.w16(PLAYER + 0x250a, 99)
    e.hud(7, 1 + 4)
    e.hud(8, 1)
    e.hud(9, 1 + 3)
    e.update()
    s = e.layers()
    check('pin_shake_frame', e.shown_as(L('PIN_SLIDER'), F('PIN_BLUE') + 4, (bar[0], bar[1] + 1)))
    check('pin_box', s[L('PIN_BOX')]['pos'] == box[:2] and s[L('PIN_BOX')]['size'] == box[2:] and
          s[L('PIN_BOX')]['colours'] == (0xa0000000,) * 4)
    check('pin_buttons_drop', e.shown_as(L('BTN_X'), F('BTN_X'), (d['HUDP_BTN_X_X'], d['HUDP_BTN_X_Y'] + 4)) and
          e.shown_as(L('BTN_A'), F('BTN_A'), (d['HUDP_BTN_A_X'], d['HUDP_BTN_A_Y'] + 1)))
    check('pin_bar_placed', e.shown_as(L('PIN_BAR'), F('PIN_BAR'), bar))

    # ------------------------------------------------------------------------------------- FINISH
    fins = []
    for t in (0, 1, 4, 12, 24):
        for no in (105, 157):
            e.reset()
            e.set(7, MON)
            e.w16(PLAYER + 0x250a, no)
            e.hud(10, 1 + t)
            e.update()
            s = e.layers()
            alpha = int((1 - max(0.0, math.sin(t * 0.04))) * 160)
            frame = F('FINISH') + t
            empty = not e.frames[frame][6]
            fins.append((empty and not s[L('FINISH')]['shown'] or
                         e.shown_as(L('FINISH'), frame, (d['HUDP_FINISH_X'], d['HUDP_FINISH_Y']))) and
                        s[L('PIN_BOX')]['shown'] and abs((s[L('PIN_BOX')]['colours'][0] >> 24) - alpha) <= 1 and
                        not e.shown() & (pin - {L('PIN_BOX')}))
    check('finish_burst', all(fins))
    e.reset()
    e.w16(PLAYER + 0x250a, 0)
    e.hud(10, 1 + 3)
    e.update()
    check('finish_only_in_finisher', L('FINISH') not in e.shown() and L('PIN_BOX') not in e.shown())
    # sprites shown last tick go away when their state ends (no reset in between)
    e.reset()
    e.set(7, MON)
    e.w16(PLAYER + 0x250a, 99)
    e.set(8, 10000)
    e.hud(0, 5)
    e.hud(1, 3)
    e.uc.mem_write(REC + 0x40, struct.pack('<3f', 2000, -300, 0))
    e.call('test_marker_on', PLAYER, MON)
    e.update()
    full = e.shown()
    e.set(7, 0)
    e.w16(PLAYER + 0x250a, 0)
    e.set(8, 0)
    e.hud(1, 0)
    e.uc.mem_write(REC + 0x40, struct.pack('<3f', 6000, -300, 0))
    e.update()
    check('ended_layers_hide', len(full) >= 4 + 1 + 1 + 1 + 10 + 5 - 5 and pin <= full and
          {L('HORSESHOE'), L('SPEND'), L('FILL'), L('SHIMMER0')} <= full and e.shown() == base)
    e.local = HEAP + 0x2f0900
    e.update()
    check('gauge_hides_without_state', not e.shown())
    e.local = PLAYER

    # ------------------------------------------------------------------------------------- events (ms_act.c)
    e.reset()
    e.set(8, 4000)
    e.call('test_gauge', PLAYER, -200 & 0xffffffff)
    check('small_loss_no_spend', e.timer(1) == 0)
    e.call('test_gauge', PLAYER, -2000 & 0xffffffff)
    check('bar_spent_flash', e.timer(1) == 1)
    e.reset()
    e.set(8, 1800)
    e.call('test_gauge', PLAYER, -2000 & 0xffffffff)
    check('no_flash_without_a_bar', e.timer(1) == 0)
    e.reset()
    e.set(8, 3900)
    e.call('test_gauge', PLAYER, 200)
    check('bar_filled_flash', [e.timer(2 + i) for i in range(5)] == [0, 1, 0, 0, 0])
    e.reset()
    e.set(8, 0)
    e.call('test_gauge', PLAYER, 10000)
    check('all_bars_filled', [e.timer(2 + i) for i in range(5)] == [1] * 5)
    lengths = {1: 31, 2: 21, 7: 11, 8: 4, 10: 25}
    aged = []
    for field, length in lengths.items():
        e.reset()
        e.hud(field, 1)
        seen = []
        for _ in range(2 * length + 4):
            seen.append(e.timer(field))
            e.call('test_hud_tick', PLAYER, 1)       # half a tick
        live = [v for v in seen if v]
        aged.append(len(live) == 2 * length and max(live) == length + 0.5 and seen[-1] == 0)
    check('timers_run_their_mhf_lengths', all(aged))
    e.reset()
    e.hud(0, 20929)
    e.call('test_hud_tick', PLAYER, 4)
    check('clock_wraps', e.timer(0) == 1.0)
    e.reset()
    e.call('test_pin_hold', PLAYER)
    e.set(7, MON)
    e.w16(PLAYER + 0x13f8, 0x20)
    e.call('test_pin_tick', PLAYER, 99)
    check('mash_top_button', e.timer(7) == 1 and e.timer(8) == 1 and e.timer(9) == 0)
    e.reset()
    e.call('test_pin_hold', PLAYER)
    e.set(7, MON)
    e.w16(PLAYER + 0x13f8, 0x100)
    e.call('test_qte', PLAYER, 134)
    e.call('test_pin_tick', PLAYER, 99)
    check('success_starts_finish', e.timer(10) == 1 and e.timer(9) == 1)
    e.reset()
    e.hud(7, 5)
    e.hud(10, 5)
    e.set(9, MON)
    e.call('test_pin_start', PLAYER)
    check('new_pin_clears_pin_timers', e.timer(7) == 0 and e.timer(10) == 0)

    # the element enable routine walks an element's tree: calling it on a sprite crashed the game (in-game test)
    check('sprites_never_use_element_enable', 0xa33e88 not in e.engine_calls)

    failed = sorted(k for k, ok in checks.items() if not ok)
    print(json.dumps({'checks': len(checks), 'failed': failed, 'all_passed': not failed}))
    return 1 if failed else 0


if __name__ == '__main__':
    raise SystemExit(main())
