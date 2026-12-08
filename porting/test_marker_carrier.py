"""Compiled ARM Unicorn regression test for Issue #4A (duplicate/orphaned magnetic marker orbs).

Verifies against the compiled ms_act.c carrier functions (fx_at, fx_follow, fx_stop, fx_kill_tick):
1. fx_follow resets proxy+0x1ac = 0.0f on every tracking update so GU's 300-frame (5 s) unattached
   proxy timeout (0x433fc -> 0x329880 mode-0 stop) never fires and never orphans long-lived uEffs.
2. fx_stop on a proxy whose child uEff is still in unit_state == 0 defers MS_EFX_STOP(proxy, 1)
   instead of calling uEff[+0x40] (0x43f70) prematurely (which ignores unit_state == 0), keeps
   proxy+0x1ac reset while waiting, and completes MS_EFX_STOP(proxy, 1) on the next fx_kill_tick
   once unit_state transitions to 1 or 2.
3. fx_stop on a proxy with kids == 0 or child unit_state == 2 calls MS_EFX_STOP(proxy, 1) immediately.
4. fx_follow does not thrash a newly posted carrier (age < 2 ticks) on rapid movement, and cleanly
   stops + reposts once age >= 2 ticks and displacement >= repost cm.
"""
import json
import struct
from unicorn import arm_const as A
from test_runtime import Emulator, BASE, PLAYER, HEAP, VECTOR
from build_module import HERE, MS, UPMOD, OUT, run, symbols

PEL = HEAP + 0x5000
CARRIER = HEAP + 0x6000
EFF_VT = BASE + 0x17317dc
EXPORTS = ['test_mc_at', 'test_mc_follow', 'test_mc_stop', 'test_mc_kill_tick']


def compile_test():
    folder = OUT / 'regression'
    folder.mkdir(parents=True, exist_ok=True)
    flags = ['--target=armv7a-none-eabihf', '-mcpu=cortex-a57', '-marm', '-mfloat-abi=hard',
             '-ffreestanding', '-fno-builtin', '-nostdlib', '-O2', '-ffunction-sections', '-fdata-sections',
             '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-DMS_RECOMP',
             '-I', MS / 'module', '-I', MS / 'gen', '-I', UPMOD, '-I', OUT]
    obj, elf = folder / 'marker-carrier.o', folder / 'marker-carrier.elf'
    run('clang', *flags, '-c', HERE / 'tests/marker_carrier_harness.c', '-o', obj)
    run('ld.lld', '-m', 'armelf_linux_eabi', '-static', '--gc-sections', '--image-base=0x10000',
        '-e', EXPORTS[0], *[v for n in EXPORTS for v in ('-u', n)], '-o', elf, obj)
    data = elf.read_bytes()
    return data, symbols(data)


class CarrierEmu(Emulator):
    def __init__(self, binary):
        super().__init__(binary)
        self.posts = []
        self.stops = []
        self.moves = []
        self.w32(PLAYER + 0x3304, PEL)
        self.uc.mem_write(PLAYER + 0x1054, b'\x01')

    def engine(self, u, address, size, arg):
        off = address - BASE
        if off == 0x40b10:
            req = u.reg_read(A.UC_ARM_REG_R0)
            u.mem_write(req, bytes(0xd8))
            u.mem_write(req + 0xc, b'\xfe')
        elif off == 0x282548:
            pid = u.reg_read(A.UC_ARM_REG_R3)
            hp = self.heap_base + 0x100000 + (len(self.posts) + 1) * 0x1000
            self.proxy(hp, pid)
            self.w32(hp + 0x158, 0)
            self.w32(hp + 0x15c, 0)
            self.uc.mem_write(hp + 0x1a8, struct.pack('<ff', 300.0, 0.0))
            self.posts.append((hp, pid))
            u.reg_write(A.UC_ARM_REG_R0, hp)
        elif off == 0x32a400:  # MS_EFX_STOP(proxy, mode)
            hp = u.reg_read(A.UC_ARM_REG_R0)
            mode = u.reg_read(A.UC_ARM_REG_R1)
            self.stops.append((hp, mode))
            if mode == 1:
                # Model GU 0x32a258 -> uEff[+0x40] (0x43f70): ONLY kills child if unit_state in {1, 2}!
                kids = struct.unpack('<I', self.uc.mem_read(hp + 0x15c, 4))[0]
                for c in range(min(kids, 2)):
                    eh = struct.unpack('<I', self.uc.mem_read(hp + 0x150 + 4 * c, 4))[0]
                    if eh:
                        st = struct.unpack('<I', self.uc.mem_read(eh + 0xc, 4))[0]
                        if (st & 7) in (1, 2):
                            self.w32(eh + 0xc, (st & ~7) | 3)
                self.uc.mem_write(hp + 0x30, b'\x02')
        elif off == 0x32a45c:  # MS_EFX_SET_POS
            hp = u.reg_read(A.UC_ARM_REG_R0)
            self.moves.append(hp)
        else:
            return super().engine(u, address, size, arg)
        u.reg_write(A.UC_ARM_REG_PC, u.reg_read(A.UC_ARM_REG_LR))

    def attach_child(self, hp, unit_state):
        eh = hp + 0x800  # proxy() uses +0x400/+0x600/+0x700 for PEL/table/record
        self.uc.mem_write(eh, bytes(0x200))
        self.w32(eh, EFF_VT)
        self.w32(eh + 0xc, unit_state)
        self.uc.mem_write(hp + 0x158, b'\x00')
        self.w32(hp + 0x15c, 1)
        self.w32(hp + 0x150, eh)
        return eh

    def set_vec(self, x, y, z):
        self.uc.mem_write(VECTOR, struct.pack('<3f', x, y, z))

    def set_params(self, repost, tk):
        self.uc.mem_write(VECTOR + 16, struct.pack('<2f', repost, tk))

    def f32(self, addr):
        return struct.unpack('<f', self.uc.mem_read(addr, 4))[0]

    def u32(self, addr):
        return struct.unpack('<I', self.uc.mem_read(addr, 4))[0]


def main():
    binary = compile_test()
    checks = {}

    # 1. Timeout reset: proxy+0x1ac approaches 300.0f; fx_follow resets it to 0.0f
    e = CarrierEmu(binary)
    e.uc.mem_write(CARRIER, bytes(64))
    e.set_vec(100.0, 50.0, 200.0)
    e.call('test_mc_at', PLAYER, CARRIER, VECTOR)
    hp1 = e.posts[0][0]
    e.uc.mem_write(hp1 + 0x1ac, struct.pack('<f', 295.0))
    e.set_params(150.0, 0.5)
    e.call('test_mc_follow', PLAYER, CARRIER, VECTOR, VECTOR + 16)
    checks['timeout_reset_by_fx_follow'] = (e.f32(hp1 + 0x1ac) == 0.0 and len(e.posts) == 1 and hp1 in e.moves)

    # 2. Deferred kill when child uEff has unit_state == 0 -> completed on next tick once unit_state == 1
    e = CarrierEmu(binary)
    e.uc.mem_write(CARRIER, bytes(64))
    e.set_vec(0.0, 0.0, 0.0)
    e.call('test_mc_at', PLAYER, CARRIER, VECTOR)
    hp = e.posts[0][0]
    eh = e.attach_child(hp, unit_state=0)
    e.uc.mem_write(hp + 0x1ac, struct.pack('<f', 250.0))
    e.call('test_mc_stop', CARRIER)
    checks['unit_state_0_deferred_not_stopped_early'] = (len(e.stops) == 0 and e.f32(hp + 0x1ac) == 0.0)
    # Still unit_state 0 on next tick: stays deferred, keeps age reset
    e.uc.mem_write(hp + 0x1ac, struct.pack('<f', 100.0))
    e.call('test_mc_kill_tick')
    checks['unit_state_0_waits_and_resets_age'] = (len(e.stops) == 0 and e.f32(hp + 0x1ac) == 0.0)
    # Unit manager promotes uEff to unit_state = 1 -> next fx_kill_tick kills it cleanly!
    e.w32(eh + 0xc, 1)
    e.call('test_mc_kill_tick')
    checks['unit_state_1_completes_deferred_kill'] = (e.stops == [(hp, 1)] and (e.u32(eh + 0xc) & 7) == 3)
    # Subsequent tick does not double-stop
    e.call('test_mc_kill_tick')
    checks['deferred_slot_cleared_after_kill'] = (len(e.stops) == 1)

    # 3. Immediate kill when child uEff has unit_state == 2
    e = CarrierEmu(binary)
    e.uc.mem_write(CARRIER, bytes(64))
    e.set_vec(0.0, 0.0, 0.0)
    e.call('test_mc_at', PLAYER, CARRIER, VECTOR)
    hp = e.posts[0][0]
    eh = e.attach_child(hp, unit_state=2)
    e.call('test_mc_stop', CARRIER)
    checks['unit_state_2_killed_immediately'] = (e.stops == [(hp, 1)] and (e.u32(eh + 0xc) & 7) == 3)

    # 4. Immediate kill when kids == 0 (proxy not yet started -> sets state=2 so uEff is never created)
    e = CarrierEmu(binary)
    e.uc.mem_write(CARRIER, bytes(64))
    e.set_vec(0.0, 0.0, 0.0)
    e.call('test_mc_at', PLAYER, CARRIER, VECTOR)
    hp = e.posts[0][0]
    e.call('test_mc_stop', CARRIER)
    checks['kids_0_killed_immediately'] = (e.stops == [(hp, 1)] and e.uc.mem_read(hp + 0x30, 1)[0] == 2)

    # 5. Rapid movement gating: age < 2.0 ticks moves instead of thrashing; age >= 2.0 cleanly stops + reposts
    e = CarrierEmu(binary)
    e.uc.mem_write(CARRIER, bytes(64))
    e.set_vec(0.0, 0.0, 0.0)
    e.call('test_mc_at', PLAYER, CARRIER, VECTOR)
    hp = e.posts[0][0]
    eh = e.attach_child(hp, unit_state=2)
    e.set_vec(300.0, 0.0, 0.0)  # moved 300 cm (> 150)
    e.set_params(150.0, 0.5)
    e.call('test_mc_follow', PLAYER, CARRIER, VECTOR, VECTOR + 16)
    checks['rapid_motion_under_2_ticks_no_thrash'] = (len(e.posts) == 1 and len(e.stops) == 0)
    # Advance to age >= 2.0 ticks -> stops old proxy cleanly and posts new one!
    e.set_params(150.0, 2.0)
    e.call('test_mc_follow', PLAYER, CARRIER, VECTOR, VECTOR + 16)
    checks['moved_at_2_ticks_stops_and_reposts'] = (len(e.posts) == 2 and e.stops == [(hp, 1)] and (e.u32(eh + 0xc) & 7) == 3)

    report = {'checks': checks, 'all_passed': all(checks.values())}
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/marker-carrier-regression.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'checks': len(checks), 'failed': [k for k, v in checks.items() if not v],
                      'all_passed': report['all_passed']}))
    assert report['all_passed'], checks


if __name__ == '__main__':
    main()
