"""Compiled regression: the Magnetic Pin's two gates (balance pass).

A pin needs (a) a monster magnetised by this hunter's damage (more for each later pin) and (b) a leap that spent
the form's active Magnetise. Runs the real ms_act.c as ARM under Unicorn against synthetic engine objects.
"""
import json
import struct

from unicorn import arm_const as A

from test_runtime import Emulator, BASE, PLAYER, HEAP, RET
from build_module import HERE, OUT, MS, UPMOD, run, symbols

MON, REC, VT, ATK = HEAP + 0x200000, HEAP + 0x220000, HEAP + 0x240000, PLAYER + 0x3020
BODY, IDS, JOINTS = HEAP + 0x250000, HEAP + 0x251000, HEAP + 0x252000
EXPORTS = ['test_reset', 'test_new_hunter', 'test_tick', 'test_hit_window', 'test_ready', 'test_built', 'test_pins',
           'test_need', 'test_pinned', 'test_set', 'test_get', 'test_on_hit', 'test_action_start', 'test_pin_start',
           'test_blocked', 'test_prelaunch', 'test_mag_tick', 'test_mv']
MODE, MAG_C, MAG_I, MAGV_C, MAGV_I, LEAP, ACTION, PINMON, GAUGE, PENDING, ARMED = range(11)


def compile_test():
    folder = OUT / 'regression'
    folder.mkdir(parents=True, exist_ok=True)
    obj, elf = folder / 'pin-magnet.o', folder / 'pin-magnet.elf'
    run('clang', '--target=armv7a-none-eabihf', '-mcpu=cortex-a57', '-marm', '-mfloat-abi=hard', '-ffreestanding',
        '-fno-builtin', '-nostdlib', '-O2', '-ffunction-sections', '-fdata-sections', '-fno-unwind-tables',
        '-fno-asynchronous-unwind-tables', '-DMS_RECOMP', '-I', MS / 'module', '-I', MS / 'gen', '-I', UPMOD,
        '-I', OUT, '-c', HERE / 'tests/pin_magnet_harness.c', '-o', obj)
    run('ld.lld', '-m', 'armelf_linux_eabi', '-static', '--gc-sections', '--image-base=0x10000', '-e', EXPORTS[0],
        *[v for n in EXPORTS for v in ('-u', n)], '-o', elf, obj)
    data = elf.read_bytes()
    return data, symbols(data)


class Magnet(Emulator):
    """engine calls the tested paths make; every other call is recorded and returns 0"""

    def __init__(self, binary):
        super().__init__(binary)
        self.monster = MON
        self.engine_calls = []
        self.posted_at = []
        self.w32(MON + 0x1428, REC)
        self.w16(MON + 0xb5f0, 58)
        self.w16(REC + 0x1b6, 3)
        self.w32(REC + 0x370, 5000)
        self.w32(REC + 0x374, 5000)
        self.uc.mem_write(MON + 0x1054, b'\1')
        self.uc.mem_write(MON + 0xb5f9, b'\1')      # spawned
        self.uc.mem_write(MON + 0x7652, b'\1')      # active
        self.uc.mem_write(PLAYER + 0x1054, b'\1')
        self.w32(PLAYER + 0x13cc, 1)                 # local hunter
        self.w32(PLAYER + 0x3304, HEAP + 0x150000)   # the class effect list (ms_post posts only with it)
        # one hurt volume on bone 3 (44-byte body records ending with bone -1) and that bone's joint matrix
        self.uc.mem_write(BODY, struct.pack('<6h', 3, -1, 0, 0, 0, 0) + bytes(32) + struct.pack('<h', -1) + bytes(42))
        ids = bytearray([255]) * 256
        ids[3] = 0
        self.uc.mem_write(IDS, bytes(ids))
        self.w32(MON + 0x498, IDS)
        self.w32(MON + 0x494, JOINTS)
        self.uc.mem_write(JOINTS + 0x10, struct.pack('<16f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 11, 500, 33, 1))
        self.w32(PLAYER, VT)
        for slot in range(0, 600):
            self.w32(VT + 4 * slot, BASE + 0x100000)

    def engine(self, u, address, size, arg):
        off = address - BASE
        if off == 0x2a84d8:                            # the game's landing test: y <= ground, then snaps to it
            p = u.reg_read(A.UC_ARM_REG_R0)
            y, ground = (struct.unpack('<f', u.mem_read(p + at, 4))[0] for at in (0x44, 0x10f0))
            if y <= ground:
                u.mem_write(p + 0x44, struct.pack('<f', ground))
            u.reg_write(A.UC_ARM_REG_R0, int(y <= ground))
        elif off == 0x5ceb4:
            u.reg_write(A.UC_ARM_REG_R0, self.monster if u.reg_read(A.UC_ARM_REG_R1) == 0 else 0)
        elif off in (0x282548, 0x40b10, 0x40b50, 0x32a400, 0x32a45c):
            if off == 0x282548:
                request = struct.unpack('<I', u.mem_read(u.reg_read(A.UC_ARM_REG_SP), 4))[0]
                self.posted_at.append(struct.unpack('<3f', u.mem_read(request + 0xc0, 12)))
            return super().engine(u, address, size, arg)
        elif off == 0x710b0:
            u.reg_write(A.UC_ARM_REG_R0, BODY)
        else:
            self.engine_calls.append(off)
            u.reg_write(A.UC_ARM_REG_R0, 0)
        u.reg_write(A.UC_ARM_REG_PC, u.reg_read(A.UC_ARM_REG_LR))

    def signed(self, value):
        return struct.unpack('<i', struct.pack('<I', value))[0]

    def damage(self, amount):
        hp = struct.unpack('<i', self.uc.mem_read(REC + 0x370, 4))[0]
        self.uc.mem_write(REC + 0x370, struct.pack('<i', hp - amount))

    def hit(self, amount):
        self.call('test_hit_window', MON)
        self.damage(amount)
        self.call('test_tick', PLAYER, 2)


def suite(binary):
    checks = {}
    e = Magnet(binary)
    e.uc.mem_write(REC + 0x40, struct.pack('<3f', 100, 0, 200))     # the monster's origin
    e.call('test_reset', PLAYER)
    e.call('test_tick', PLAYER, 2)
    checks['first_pin_needs_18_percent'] = e.call('test_need', MON) == 900
    e.damage(2000)                                    # HP lost without one of our hits
    e.call('test_tick', PLAYER, 2)
    checks['damage_without_hit_ignored'] = e.call('test_built', MON) == 0
    e.hit(450)
    checks['half_way_not_ready'] = e.call('test_built', MON) == 450 and e.call('test_ready', MON) == 0
    e.call('test_tick', PLAYER, 200)                  # window over (100 ticks)
    e.damage(300)
    e.call('test_tick', PLAYER, 2)
    checks['damage_after_window_ignored'] = e.call('test_built', MON) == 450
    e.call('test_hit_window', MON)                    # a window left open while the hunter is carted to camp
    e.uc.mem_write(PLAYER + 0x1054, bytes([0]))
    e.damage(100)
    e.call('test_tick', PLAYER, 2)
    checks['nothing_counts_from_another_area'] = e.call('test_built', MON) == 450
    e.uc.mem_write(PLAYER + 0x1054, bytes([1]))
    e.w32(REC + 0x370, 5000 - 2750)                   # (keeps the later HP figures as before)
    e.call('test_tick', PLAYER, 200)
    e.hit(449)
    checks['one_short_not_ready'] = e.call('test_ready', MON) == 0
    posts = e.calls['post']
    e.hit(1)
    checks['threshold_ready'] = e.call('test_ready', MON) == 1 and e.call('test_built', MON) == 900

    # the ready monster's orb: one post above its highest hurt-volume joint (y 500), then moved with it
    def ticks(n=1):
        for _ in range(n):
            e.call('test_tick', PLAYER, 2)

    ticks(40)
    checks['ready_monster_shows_one_orb_above'] = (e.calls['post'] == posts + 1
                                                   and e.posted_at[-1] == (100.0, 590.0, 200.0))
    posts, moves = e.calls['post'], e.calls['move']
    e.uc.mem_write(REC + 0x40, struct.pack('<3f', 900, 0, 200))
    ticks(3)
    checks['orb_follows_the_monster'] = e.calls['post'] == posts and e.calls['move'] >= moves + 3
    stops = e.calls['stop']
    for where, offset, away in (('other_area', 0x1054, 2), ('despawned', 0xb5f9, 0)):
        e.uc.mem_write(MON + offset, bytes([away]))
        stops, posts = e.calls['stop'], e.calls['post']
        ticks(40)
        checks[f'orb_hidden_{where}'] = e.calls['stop'] == stops + 1 and e.calls['post'] == posts
        e.uc.mem_write(MON + offset, bytes([1]))
        ticks(5)
        checks[f'orb_returns_after_{where}'] = e.calls['post'] == posts + 1
    e.uc.mem_write(MON + 0x7652, bytes([0]))
    stops, posts = e.calls['stop'], e.calls['post']
    ticks(20)
    checks['orb_survives_brief_inactivity'] = e.calls['stop'] == stops and e.calls['post'] == posts
    ticks(20)
    checks['orb_hidden_when_inactive'] = e.calls['stop'] == stops + 1
    e.uc.mem_write(MON + 0x7652, bytes([1]))
    ticks(2)
    stops = e.calls['stop']
    e.call('test_pinned', MON)
    ticks(2)
    checks['orb_stops_when_pinned'] = e.calls['stop'] == stops + 1 and e.call('test_ready', MON) == 0
    e.hit(1300)
    ticks(2)
    stops = e.calls['stop']
    e.monster = 0
    ticks(2)
    checks['orb_stops_when_monster_gone'] = e.calls['stop'] == stops + 1
    e.w32(REC + 0x370, 5000)
    e.monster = MON
    ticks(1)
    e.hit(900)
    ticks(2)
    stops = e.calls['stop']
    e.damage(10000)                                        # killed
    ticks(2)
    checks['orb_stops_when_monster_dies'] = e.calls['stop'] == stops + 1
    e.w32(REC + 0x370, 5000)

    # the pin leaps must lift off even when the ground height under the hunter is a little below him (slopes)
    for action in (94, 97):
        for above in (0.0, 0.5, 8.0):
            e.uc.mem_write(PLAYER + 0x40, struct.pack('<3f', 0, 100 + above, 0))
            e.uc.mem_write(PLAYER + 0x10f0, struct.pack('<f', 100))
            checks[f'leap_{action}_lifts_from_{above:g}cm'] = e.call('test_prelaunch', PLAYER, action) == 0

    # pin leap: needs the form's active Magnetise, spends it, then needs the magnetised monster
    e.call('test_set', PLAYER, MAG_C, 1)
    e.call('test_set', PLAYER, MAGV_C, 2000)
    checks['follow_up_allowed_when_active'] = e.call('test_blocked', PLAYER, 9, 0x10, 11) == 0
    e.call('test_set', PLAYER, MAG_C, 0)
    checks['follow_up_blocked_when_charging'] = e.call('test_blocked', PLAYER, 9, 0x10, 11) == 1
    e.call('test_set', PLAYER, MAG_C, 2)
    checks['follow_up_blocked_in_lockout'] = all(e.call('test_blocked', PLAYER, 9, 0x10, n) == 1
                                                 for n in (11, 135))
    checks['neutral_assault_unaffected'] = (e.call('test_blocked', PLAYER, 9, 1, 0) == 0
                                            and e.call('test_blocked', PLAYER, 9, 0x10, 0) == 0)
    checks['other_inputs_unaffected'] = e.call('test_blocked', PLAYER, 10, 0x10, 11) == 0
    e.call('test_set', PLAYER, MODE, 1)
    e.call('test_set', PLAYER, MAG_I, 1)
    checks['impact_follow_up_uses_impact_magnetise'] = e.call('test_blocked', PLAYER, 9, 0x10, 39) == 0
    e.call('test_set', PLAYER, MAG_C, 1)
    e.call('test_set', PLAYER, MAG_I, 0)
    checks['impact_follow_ups_ignore_cutting_magnetise'] = all(e.call('test_blocked', PLAYER, 9, 0x10, n) == 1
                                                               for n in (39, 146))

    # Magnetise holds out through its own pin lead-in and leap, and ends as soon as they are over
    for form, actions, other in ((0, (11, 135, 97), 39), (1, (39, 146, 94), 11)):
        mag, magv = (MAG_C, MAGV_C) if form == 0 else (MAG_I, MAGV_I)
        for number, cat, held in [(n, 0x10, True) for n in actions] + [(other, 0x10, False), (actions[0], 1, False)]:
            e.call('test_set', PLAYER, mag, 1)
            e.call('test_set', PLAYER, magv, 1)
            e.w16(PLAYER + 0x2506, cat)
            e.w16(PLAYER + 0x250a, number)
            e.call('test_mag_tick', PLAYER, 5)
            checks[f'magnetise_{form}_{"held" if held else "ends"}_in_{cat}_{number}'] = (
                e.call('test_get', PLAYER, mag) == (1 if held else 2))
    e.w16(PLAYER + 0x2506, 0x10)                      # the cases below are Magnet Spike actions

    for action, mode, mag, magv in ((97, 0, MAG_C, MAGV_C), (94, 1, MAG_I, MAGV_I)):
        e.call('test_set', PLAYER, mag, 1)
        e.call('test_set', PLAYER, magv, 1800)
        e.call('test_set', PLAYER, GAUGE, 10000)
        e.call('test_action_start', PLAYER, action)
        checks[f'leap_{action}_spends_magnetise'] = (e.call('test_get', PLAYER, mag) == 0
                                                     and e.call('test_get', PLAYER, magv) == 0
                                                     and e.call('test_get', PLAYER, LEAP) == 1)
        e.call('test_set', PLAYER, mag, 2)
        e.call('test_set', PLAYER, magv, 700)
        e.call('test_action_start', PLAYER, action)
        checks[f'leap_{action}_without_active_keeps_lockout'] = (e.call('test_get', PLAYER, mag) == 2
                                                                 and e.call('test_get', PLAYER, magv) == 700
                                                                 and e.call('test_get', PLAYER, LEAP) == 0)

    # the pin finisher fills the gauge but charges no Magnetise; an ordinary hit does both
    atk, finisher = ATK, 77
    assert e.call('test_mv', finisher) >= 100
    for action, mode, magv in ((105, 0, MAGV_C), (157, 1, MAGV_I), (0, 0, MAGV_C)):
        e.call('test_reset', PLAYER)
        e.w16(PLAYER + 0x2506, 0x10)
        for field, value in ((MODE, mode), (ACTION, action), (ARMED, finisher)):
            e.call('test_set', PLAYER, field, value)
        e.call('test_on_hit', PLAYER, atk, MON)
        charged = e.call('test_get', PLAYER, magv)
        checks[f'action_{action}_hit_fills_gauge'] = e.signed(e.call('test_get', PLAYER, GAUGE)) > 0
        checks[f'action_{action}_hit_magnetise'] = (charged > 0) == (action == 0)

    # on-hit gate: leap hit pins only with a charged leap and a ready monster
    atk = ATK
    for leap, ready, expected in ((1, True, True), (0, True, False), (1, False, False)):
        e.call('test_reset', PLAYER)
        e.w32(REC + 0x370, 5000)
        e.call('test_tick', PLAYER, 2)
        if ready:
            e.hit(900)
        e.call('test_set', PLAYER, ACTION, 97)
        e.call('test_set', PLAYER, LEAP, leap)
        e.call('test_on_hit', PLAYER, atk, MON)
        checks[f'pin_leap{leap}_ready{int(ready)}'] = (e.call('test_get', PLAYER, PENDING) == MON) == expected
    e.call('test_reset', PLAYER)
    e.w32(REC + 0x370, 5000)
    e.call('test_tick', PLAYER, 2)
    e.hit(900)
    e.call('test_set', PLAYER, ACTION, 97)
    e.call('test_set', PLAYER, LEAP, 1)
    e.w16(PLAYER + 0x2506, 1)                          # the leap was interrupted by a GU action
    e.call('test_on_hit', PLAYER, atk, MON)
    checks['no_pin_after_interrupted_leap'] = e.call('test_get', PLAYER, PENDING) == 0
    e.w16(PLAYER + 0x2506, 0x10)

    e.w32(PLAYER + 0x13cc, 0)                         # another player's hunter keeps the old behaviour
    e.call('test_reset', PLAYER)
    e.call('test_set', PLAYER, ACTION, 97)
    e.call('test_on_hit', PLAYER, atk, MON)
    checks['remote_hunter_unchanged'] = e.call('test_get', PLAYER, PENDING) == MON
    e.w32(PLAYER + 0x13cc, 1)

    # a successful pin spends the monster's magnetisation and raises the next threshold
    e.call('test_reset', PLAYER)
    e.w32(REC + 0x370, 5000)
    e.call('test_tick', PLAYER, 2)
    e.hit(900)
    e.call('test_set', PLAYER, PENDING, MON)
    e.call('test_pin_start', PLAYER)
    checks['pin_resets_and_raises'] = (e.call('test_ready', MON) == 0 and e.call('test_built', MON) == 0
                                       and e.call('test_pins', MON) == 1 and e.call('test_need', MON) == 1300)
    e.call('test_set', PLAYER, PINMON, MON)
    e.call('test_on_hit', PLAYER, atk, MON)             # the finisher's own hit on the pinned monster
    e.damage(500)
    e.call('test_tick', PLAYER, 2)
    checks['no_build_up_while_pinned'] = e.call('test_built', MON) == 0
    e.call('test_on_hit', PLAYER, atk, MON)
    e.call('test_set', PLAYER, PINMON, 0)
    e.damage(300)                                       # right after the pin, without a new hit
    e.call('test_tick', PLAYER, 2)
    checks['no_leftover_window_after_pin'] = e.call('test_built', MON) == 0
    e.hit(1300)
    checks['second_pin_at_26_percent'] = e.call('test_ready', MON) == 1
    e.call('test_pinned', MON)
    checks['third_pin_at_34_percent'] = e.call('test_need', MON) == 1700

    # identity: another monster at the same address, or a new hunter object, starts over
    e.hit(1000)
    e.w16(REC + 0x1b6, 4)
    e.call('test_tick', PLAYER, 2)
    checks['new_monster_starts_over'] = (e.call('test_pins', MON) == 0 and e.call('test_built', MON) == 0)
    e.hit(400)
    e.call('test_new_hunter', PLAYER)
    e.call('test_tick', PLAYER, 2)
    checks['new_hunter_starts_over'] = e.call('test_built', MON) == 0
    e.uc.mem_write(MON + 0xb5f7, b'\1')
    e.call('test_tick', PLAYER, 2)
    checks['small_monsters_ignored'] = e.call('test_built', MON) == 0xffffffff
    return checks


def main():
    checks = suite(compile_test())
    print(json.dumps(checks, indent=1))
    failed = [k for k, v in checks.items() if not v]
    assert not failed, failed
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/pin-magnet-regression.json').write_text(json.dumps(checks, indent=1) + '\n', encoding='utf-8')
    print(f'{len(checks)} pin / magnetisation checks passed')


if __name__ == '__main__':
    main()
