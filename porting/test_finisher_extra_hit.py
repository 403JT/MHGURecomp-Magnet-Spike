"""beta.7.5: the magnetised Finishing Slash's extra hit comes with the swing.

MHF spawns special #10 at frame 38 of motion 1035 (the swing, 0x10334b11). Up to beta.7 the module spawned it at
frame 38 of whatever motion was playing, so it came out during the wind-up (step 0), which also passes frame 38.

Plays actions 152 / 154 / 155 through both steps with the real compiled ms_act.c and the game's own frame predicate,
counting every attack the module arms (the damage itself is the game's). Also plays the module's other code-spawned
specials (Guard Counter successes 57 / 76 / 77), which must be as before.
"""
import json
import re
import struct
import sys

from unicorn import arm_const as A

from build_module import HERE, OUT, MS, UPMOD, run, symbols
from prepare_frontier import CONVERTER
from test_pin_magnet import Magnet, EXPORTS, MAG_C, MAG_I, MODE
from test_runtime import BASE, HEAP, PLAYER

FINISHING_SLASHES = (152, 154, 155)
ARM, PREDICATE = 0x2b7240, range(0x280e4c, 0x280f21)


def compile_test():
    folder = OUT / 'regression'
    folder.mkdir(parents=True, exist_ok=True)
    obj, elf = folder / 'finisher-hit.o', folder / 'finisher-hit.elf'
    run('clang', '--target=armv7a-none-eabihf', '-mcpu=cortex-a57', '-marm', '-mfloat-abi=hard', '-ffreestanding',
        '-fno-builtin', '-nostdlib', '-O2', '-ffunction-sections', '-fdata-sections', '-fno-unwind-tables',
        '-fno-asynchronous-unwind-tables', '-DMS_RECOMP', '-I', MS / 'module', '-I', MS / 'gen', '-I', UPMOD,
        '-I', OUT, '-c', HERE / 'tests/pin_magnet_harness.c', '-o', obj)
    exports = EXPORTS + ['ms_act']
    run('ld.lld', '-m', 'armelf_linux_eabi', '-static', '--gc-sections', '--image-base=0x10000', '-e', exports[0],
        *[v for n in exports for v in ('-u', n)], '-o', elf, obj)
    data = elf.read_bytes()
    return data, symbols(data)


class Move(Magnet):
    """one local hunter playing an action, frame by frame"""

    def __init__(self, binary):
        super().__init__(binary)
        self.uc.mem_write(BASE, (HERE / 'work/gu_main/mem.bin').read_bytes())
        self.w32(BASE + 0x1851fe0, HEAP + 0x30000)
        self.arms, self.now = [], None
        self.call('test_reset', PLAYER)                 # once: state then carries from move to move, as in game

    def engine(self, u, address, size, arg):
        off = address - BASE
        if off in PREDICATE:                            # the game's own "motion frame reached" runs natively
            return
        if off == ARM:
            self.arms.append((*self.now, u.reg_read(A.UC_ARM_REG_R2)))
            u.reg_write(A.UC_ARM_REG_PC, u.reg_read(A.UC_ARM_REG_LR))
            return
        return super().engine(u, address, size, arg)

    def float_(self, at, value):
        self.uc.mem_write(PLAYER + at, struct.pack('<f', value))

    def byte(self, at, value=None):
        if value is not None:
            self.uc.mem_write(PLAYER + at, bytes([value]))
        return self.uc.mem_read(PLAYER + at, 1)[0]

    def play(self, action, lengths, magnetise='none', ends_at=None):
        """play every step to its length; magnetise: 'form' (the action's), 'other' or 'none'; ends_at (step, frame):
        Magnetise runs out just before that update -> [(step, frame, hit)] armed"""
        self.arms = []
        self.w16(PLAYER + 0x2506, 0x10)
        self.w16(PLAYER + 0x250a, action)
        self.byte(5, 0)
        self.byte(0x4b6, 0)
        self.float_(0x1c, 1.0)
        self.float_(0x504, 1000.0)
        self.now = (-1, 0)
        self.call('ms_act', PLAYER)                     # action start + step 0
        assert self.byte(5) == 1, self.byte(5)
        mode = self.call('test_get', PLAYER, MODE)
        field = {'form': (MAG_C, MAG_I)[mode], 'other': (MAG_C, MAG_I)[mode ^ 1], 'none': None}[magnetise]
        for each in (MAG_C, MAG_I):
            self.call('test_set', PLAYER, each, int(each == field))
        for step, length in enumerate(lengths):
            assert self.byte(5) == step + 1, (action, step, self.byte(5))
            for frame in range(length + 1):
                if ends_at == (step, frame):
                    self.call('test_set', PLAYER, field, 0)
                self.now = (step, frame)
                self.float_(0x4fc, float(frame))
                self.float_(0x14d0, float(frame - 1))   # last update's frame + this update's advance
                self.float_(0x14d4, 1.0)
                self.byte(0x4b6, 4 if frame == length else 0)           # the motion's end flag
                self.call('ms_act', PLAYER)
                if self.byte(5) != step + 1:
                    break
            self.byte(0x4b6, 0)
        return self.arms


def main():
    sys.path.insert(0, str(CONVERTER / 'tools'))
    import arcpack
    source = (MS / 'gen/ms_data.inc').read_text(encoding='utf-8')
    macro = {k: int(v) for k, v in re.findall(r'#define (MS_MAG_BASE|MS_HIT_SPECIAL_\d+) (\d+)', source)}
    base, extra = macro['MS_MAG_BASE'], macro['MS_HIT_SPECIAL_10']
    steps = {}
    for fields, no in re.findall(r'\{([^}]+)\},\s*/\* (\d+):',
                                 source.split('static const struct ms_step ms_steps[] = {', 1)[1].split('};', 1)[0]):
        steps.setdefault(int(no), []).append([int(v) for v in fields.split(',')])
    bank = next(d for p, t, d in arcpack.read(
        (CONVERTER / 'weapons/magnet_spike/romfs/nativeNX/arc/player/quest/w05.arc').read_bytes())[1]
        if p == 'player\\mot\\w05\\w05' and d[:4] == b'LMT\0')

    def length(slot):
        return struct.unpack_from('<IIIi', bank, struct.unpack_from('<I', bank, 8 + 4 * slot)[0])[2]

    binary = compile_test()
    checks, failures = {}, []

    def check(name, ok, detail=None):
        checks[name] = checks.get(name, True) and bool(ok)
        if not ok:
            failures.append((name, detail))

    played = {}
    for action in FINISHING_SLASHES:
        lengths = [length(s[1]) for s in steps[action]]
        check('two_steps_and_a_wind_up_longer_than_frame_38', len(lengths) == 2 and lengths[0] > 38
              and lengths[1] > 38, (action, lengths))
        e = Move(binary)
        for magnetise in ('form', 'other', 'none', 'form'):         # the last one: a repeated move arms again
            arms = e.play(action, lengths, magnetise)
            played[f'{action} {magnetise}'] = arms
            special = [a for a in arms if a[2] % base == extra]
            own = [a for a in arms if a[2] % base != extra]
            check('nothing_is_armed_during_the_wind_up', all(a[0] == 1 for a in arms), (action, magnetise, arms))
            check('own_hit_at_frame_28_of_the_swing', [a[:2] for a in own] == [(1, 28)], (action, magnetise, own))
            if magnetise == 'form':
                check('magnetised_extra_hit_once_at_frame_38_of_the_swing',
                      special == [(1, 38, extra + base)], (action, special))
            else:
                check('no_extra_hit_without_this_forms_magnetise', not special, (action, magnetise, special))
        for ends_at, want in (((0, 40), []), ((1, 38), []), ((1, 39), [(1, 38, extra + base)])):
            check('magnetise_ending_frame_is_played', ends_at[1] <= lengths[ends_at[0]], (action, ends_at, lengths))
            special = [a for a in e.play(action, lengths, 'form', ends_at) if a[2] % base == extra]
            check('magnetise_is_read_when_the_swing_reaches_frame_38', special == want, (action, ends_at, special))

    # the other specials MHF's code spawns: as before (frame 32 of their one motion, magnetised or not)
    for action, special_id in ((57, 5), (76, 6), (77, 7)):
        want = macro[f'MS_HIT_SPECIAL_{special_id}']
        lengths = [length(s[1]) for s in steps[action]]
        for magnetise in ('form', 'none'):
            arms = Move(binary).play(action, lengths, magnetise)
            played[f'{action} {magnetise}'] = arms
            found = [a for a in arms if a[2] % base == want]
            check('guard_counter_specials_unchanged',
                  found == [(0, 32, want + (base if magnetise == 'form' else 0))], (action, magnetise, arms))

    report = {'checks': checks, 'all_passed': all(checks.values()), 'armed': {k: v for k, v in played.items()},
              'failures': [str(f) for f in failures[:20]],
              'scope': 'Compiled ms_act with the native frame predicate over whole moves; arming calls counted, '
                       'damage not simulated'}
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/finisher-extra-hit-regression.json').write_text(json.dumps(report, indent=2) + '\n',
                                                                    encoding='utf-8')
    print(json.dumps({'checks': len(checks), 'moves_played': len(played), 'failed': [k for k, v in checks.items()
                      if not v], 'examples': report['failures'][:3], 'all_passed': report['all_passed']}))
    assert report['all_passed'], failures[:10]


if __name__ == '__main__':
    main()
