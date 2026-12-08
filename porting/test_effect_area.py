"""Compiled regression: the area byte of every effect the weapon posts (ms.h ms_post, ms_act.c post_at).

GU draws an effect only while the area its request carried (req+0xc, kept in the proxy at +0x1a4) is the current one
(proxy update 0x43398). The weapon posted through the hunter's reusable request (+0x2550), whose area byte keeps the
area of its first post, and post_at copied that byte, so after a scene load the hand piece, the shot, the marker and the
other effects were alive but not drawn (beta.1). The legacy source (tests/legacy-beta1, the beta.1 ms.h / ms_act.c) must
reproduce that; the current source must post every effect with the hunter's current area (+0x1054) and change nothing else.

The emulated game wrapper follows the disassembly: 0x40b10 (request ctor) zeroes the request and sets +0xc = 0xfe;
0x53b500 replaces a 0xfe area with the unit's +0x1054 (in place) and passes the request on to 0x40978.
"""
import json
import struct
from unicorn import arm_const as A
from test_runtime import Emulator, BASE, PLAYER, HEAP, VECTOR
from build_module import HERE, MS, UPMOD, OUT, run, symbols

PEL = HEAP + 0x5000
REQ = PLAYER + 0x2550            # the hunter's reusable request
OLD_AREA, NEW_AREA = 3, 6
EXPORTS = ['test_area_post_at', 'test_area_post_at_rot', 'test_area_post_n', 'test_area_effect',
           'test_area_post_n_header', 'test_area_carrier']


def compile_test(legacy):
    folder = OUT / 'regression'
    folder.mkdir(parents=True, exist_ok=True)
    name = 'effect-area-' + ('legacy' if legacy else 'fixed')
    flags = ['--target=armv7a-none-eabihf', '-mcpu=cortex-a57', '-marm', '-mfloat-abi=hard',
             '-ffreestanding', '-fno-builtin', '-nostdlib', '-O2', '-ffunction-sections', '-fdata-sections',
             '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-DMS_RECOMP',
             '-I', MS / 'module', '-I', MS / 'gen', '-I', UPMOD, '-I', OUT]
    if legacy:
        flags.append('-DMS_TEST_SOURCE="' + (HERE / 'tests/legacy-beta1/ms_act.c').as_posix() + '"')
    obj, elf = folder / (name + '.o'), folder / (name + '.elf')
    run('clang', *flags, '-c', HERE / 'tests/effect_area_harness.c', '-o', obj)
    run('ld.lld', '-m', 'armelf_linux_eabi', '-static', '--gc-sections', '--image-base=0x10000',
        '-e', EXPORTS[0], *[v for n in EXPORTS for v in ('-u', n)], '-o', elf, obj)
    data = elf.read_bytes()
    return data, symbols(data)


class Area(Emulator):
    """records every post that reaches the game's wrapper 0x282548 -> 0x53b500 -> 0x40978"""

    def __init__(self, binary):
        super().__init__(binary)
        self.posts = []

    def engine(self, u, address, size, arg):
        off = address - BASE
        if off == 0x40b10:                                   # request ctor: zeroed, +0xc = 0xfe
            req = u.reg_read(A.UC_ARM_REG_R0)
            u.mem_write(req, bytes(0xd8))
            u.mem_write(req + 0xc, b'\xfe')
        elif off == 0x282548:                                # (unit, pel, list, id, req, extra)
            unit, pel, lst, pid = (u.reg_read(r) for r in (A.UC_ARM_REG_R0, A.UC_ARM_REG_R1, A.UC_ARM_REG_R2, A.UC_ARM_REG_R3))
            req = struct.unpack('<I', u.mem_read(u.reg_read(A.UC_ARM_REG_SP), 4))[0]
            passed = bytes(u.mem_read(req, 0xd8))            # the request as the weapon built it
            area = passed[0xc]
            if area == 0xfe:                                 # 0x53b500: the unit's own area, written in place
                area = u.mem_read(unit + 0x1054, 1)[0]
                u.mem_write(req + 0xc, bytes([area]))
            self.posts.append({'unit': unit, 'pel': pel, 'list': lst, 'id': pid, 'area': area, 'req': req,
                               'passed': passed, 'own_request': req == unit + 0x2550})
            hp = self.heap_base + 0x100000 + len(self.posts) * 0x1000
            self.proxy(hp, pid)
            u.reg_write(A.UC_ARM_REG_R0, hp)
        else:
            return super().engine(u, address, size, arg)
        u.reg_write(A.UC_ARM_REG_PC, u.reg_read(A.UC_ARM_REG_LR))


def setup(binary, hunter_area, request_area, pel=PEL):
    e = Area(binary)
    e.w32(PLAYER + 0x3304, pel)
    e.uc.mem_write(PLAYER + 0x1054, bytes([hunter_area]))
    e.uc.mem_write(REQ + 0xc, bytes([request_area]))
    e.uc.mem_write(VECTOR, struct.pack('<6f', 100, 20, -30, 5, 90, 0))
    return e


PATHS = {                                                     # name -> (export, args, posts expected)
    'post_at': ('test_area_post_at', (PLAYER, 3486, VECTOR), 1),
    'post_at_rotated': ('test_area_post_at_rot', (PLAYER, 3486, VECTOR, VECTOR + 12), 1),
    'post_n_joint_records': ('test_area_post_n', (PLAYER, 3415, 3), 3),
    'effect_macro': ('test_area_effect', (PLAYER, 3415), 1),
    'post_n_header': ('test_area_post_n_header', (PLAYER, 3415, 2), 2),
}


def run_path(binary, path, hunter_area, request_area):
    e = setup(binary, hunter_area, request_area)
    export, args, _ = PATHS[path]
    e.call(export, *args)
    return e


def suite(binary, label):
    c = {}
    for path, (_, _, count) in PATHS.items():
        # after a scene load: the hunter is in NEW_AREA, its reusable request still holds the earlier area
        e = run_path(binary, path, NEW_AREA, OLD_AREA)
        c[f'{path}_posts'] = len(e.posts) == count
        c[f'{path}_loaded_area_correct'] = len(e.posts) == count and all(p['area'] == NEW_AREA for p in e.posts)
        # a hunter that never posted (request byte still 0xfe), then the first post
        e = run_path(binary, path, NEW_AREA, 0xfe)
        c[f'{path}_first_post_area_correct'] = len(e.posts) == count and all(p['area'] == NEW_AREA for p in e.posts)
    # the real sequence: a hand-piece style post at camp (it stamps the hunter's request), then the walk into another
    # area (the scene load changes +0x1054), then each kind of post
    for path in PATHS:
        e = setup(binary, OLD_AREA, 0xfe)
        e.call('test_area_post_n', PLAYER, 3415, 1)
        first = len(e.posts)
        e.uc.mem_write(PLAYER + 0x1054, bytes([NEW_AREA]))
        export, args, count = PATHS[path]
        e.call(export, *args)
        c[f'{path}_follows_area_change'] = (e.posts[0]['area'] == OLD_AREA and len(e.posts) - first == count and
                                            all(p['area'] == NEW_AREA for p in e.posts[first:]))
    # a carrier (the shot / the marker) is posted in the hunter's area
    e = setup(binary, NEW_AREA, OLD_AREA)
    e.call('test_area_carrier', PLAYER, HEAP + 0x6000, VECTOR)
    c['carrier_posts_something'] = len(e.posts) >= 1
    c['carrier_loaded_area_correct'] = len(e.posts) >= 1 and all(p['area'] == NEW_AREA for p in e.posts)
    c['info_carrier_all_posts_in_the_stale_area'] = len(e.posts) >= 1 and all(p['area'] == OLD_AREA for p in e.posts)
    # no PEL list handle: nothing is posted and nothing is written
    e = setup(binary, NEW_AREA, OLD_AREA, pel=0)
    e.call('test_area_effect', PLAYER, 3415)
    c['no_pel_posts_nothing'] = not e.posts and e.uc.mem_read(REQ + 0xc, 1)[0] == OLD_AREA
    return c


def images(binary, path, hunter_area, request_area):
    e = run_path(binary, path, hunter_area, request_area)
    return [bytes(p['passed']) for p in e.posts], [p['own_request'] for p in e.posts]


def main():
    legacy_bin, fixed_bin = compile_test(True), compile_test(False)
    legacy, fixed = suite(legacy_bin, 'legacy'), suite(fixed_bin, 'fixed')
    checks = {}
    for name, ok in fixed.items():
        if not name.startswith('info_'):                  # info_*: what the legacy source is expected to show, not a requirement
            checks['fixed_' + name] = ok
    checks['fixed_carrier_not_in_the_stale_area'] = not fixed['info_carrier_all_posts_in_the_stale_area']
    # the legacy source must reproduce the beta.1 defect on exactly the paths that used the stale byte
    for path in PATHS:
        checks[f'legacy_{path}_loaded_bug_reproduced'] = not legacy[f'{path}_loaded_area_correct']
        checks[f'legacy_{path}_first_post_was_fine'] = legacy[f'{path}_first_post_area_correct']
    checks['legacy_carrier_posts_something'] = legacy['carrier_posts_something']
    checks['legacy_carrier_bug_reproduced'] = legacy['carrier_posts_something'] and legacy['info_carrier_all_posts_in_the_stale_area']         and not legacy['carrier_loaded_area_correct']
    for path in PATHS:
        checks[f'legacy_{path}_kept_the_first_posts_area'] = not legacy[f'{path}_follows_area_change']
    # nothing else about a post changed: every byte of every request the game receives is the same except +0xc
    for path in PATHS:
        for hunter_area, request_area in ((NEW_AREA, OLD_AREA), (NEW_AREA, 0xfe), (OLD_AREA, OLD_AREA)):
            old_img, old_own = images(legacy_bin, path, hunter_area, request_area)
            new_img, new_own = images(fixed_bin, path, hunter_area, request_area)
            same = len(old_img) == len(new_img) and old_own == new_own and all(
                a[:0xc] == b[:0xc] and a[0xd:] == b[0xd:] for a, b in zip(old_img, new_img))
            checks[f'{path}_{hunter_area}_{request_area:x}_request_identical_but_area_byte'] = same
    # the hunter's reusable request ends a post holding the current area, as GU's own refresh leaves it
    e = run_path(fixed_bin, 'post_n_joint_records', NEW_AREA, OLD_AREA)
    checks['fixed_own_request_refreshed'] = e.uc.mem_read(REQ + 0xc, 1)[0] == NEW_AREA
    # only that byte of the hunter object changes
    before = bytes(setup(fixed_bin, NEW_AREA, OLD_AREA).uc.mem_read(PLAYER, 0x3400))
    e = run_path(fixed_bin, 'post_n_joint_records', NEW_AREA, OLD_AREA)
    after = bytes(e.uc.mem_read(PLAYER, 0x3400))
    changed = [i for i in range(len(before)) if before[i] != after[i]]
    checks['fixed_changes_only_the_request_area_byte'] = changed == [0x255c]
    report = {'checks': checks, 'all_passed': all(checks.values()),
              'scope': 'Real compiled ms_post / post_at / post_n_w / MS_EFFECT / fx_at (beta.1 legacy snapshot and current source); '
                       'game wrapper 0x282548 -> 0x53b500 modelled from its disassembly'}
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/effect-area-regression.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'checks': len(checks), 'failed': [n for n, v in checks.items() if not v], 'all_passed': report['all_passed']}))
    assert report['all_passed']


if __name__ == '__main__':
    main()
