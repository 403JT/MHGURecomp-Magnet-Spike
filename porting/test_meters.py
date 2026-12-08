"""beta.7: stun, magnet gauge and Magnetise gains per hit at the move's meter percent.

Runs the real on-hit code (compiled with MS_BALANCE, as the release is) for every hit entry and checks the gauge and
Magnetise gains: MHF's 600 x MV / 100 and MV x 80 / 100 (source motion values), times the policy's
action_meter_percent of the hit's move; the pin finisher (105 / 157) charges no Magnetise. Stun is checked by
test_balance.py.
"""
import json
import struct

from build_balance import generate
from build_module import HERE, OUT, MS, UPMOD, run, symbols
from test_pin_magnet import Magnet, EXPORTS, MON, ATK
from test_runtime import PLAYER

EXPORTS_M = EXPORTS + ['test_arm']


def compile_test():
    folder = OUT / 'regression'
    folder.mkdir(parents=True, exist_ok=True)
    source = folder / 'meters_harness.c'
    source.write_text('#include "pin_magnet_harness.c"\n'
                      'void test_arm(uint8_t *p, unsigned hit) { ms_of(p)->armed[0] = (uint16_t)hit; }\n',
                      encoding='utf-8')
    obj, elf = folder / 'meters.o', folder / 'meters.elf'
    run('clang', '--target=armv7a-none-eabihf', '-mcpu=cortex-a57', '-marm', '-mfloat-abi=hard', '-ffreestanding',
        '-fno-builtin', '-nostdlib', '-O2', '-ffunction-sections', '-fdata-sections', '-fno-unwind-tables',
        '-fno-asynchronous-unwind-tables', '-DMS_RECOMP', '-DMS_BALANCE', '-I', MS / 'module', '-I', MS / 'gen',
        '-I', UPMOD, '-I', OUT, '-I', HERE / 'tests', '-c', source, '-o', obj)
    run('ld.lld', '-m', 'armelf_linux_eabi', '-static', '--gc-sections', '--image-base=0x10000', '-e', EXPORTS_M[0],
        *[v for n in EXPORTS_M for v in ('-u', n)], '-o', elf, obj)
    data = elf.read_bytes()
    return data, symbols(data)


def main():
    report_data = generate()
    base = report_data['source_hit_count']
    meter = {}
    for r in report_data['hits']:
        meter[r['hit']] = meter[r['hit'] + base] = r['meter_percent']
    e = Magnet(compile_test())
    checks = {'gauge_gain_at_the_meter_percent': True, 'magnetise_charge_at_the_meter_percent': True,
              'pin_finisher_charges_no_magnetise': True}
    wrong, scaled = [], 0
    for hit, percent in sorted(meter.items()):
        for action in (0, 105, 157):
            e.call('test_reset', PLAYER)
            e.call('test_set', PLAYER, 6, action)
            e.call('test_arm', PLAYER, hit)
            e.call('test_on_hit', PLAYER, ATK, MON)
            mv = e.call('test_mv', hit)
            gauge = e.signed(e.call('test_get', PLAYER, 8))
            charge = e.call('test_get', PLAYER, 3)
            want_gauge = min(10000, 600 * mv * percent // 10000)
            want_charge = 0 if action in (105, 157) else int(min(1000.0, struct.unpack('<f', struct.pack(
                '<f', mv * 80 * percent / 10000.0))[0]))
            if gauge != want_gauge:
                checks['gauge_gain_at_the_meter_percent'] = False
                wrong.append((hit, action, 'gauge', gauge, want_gauge))
            if charge != want_charge:
                name = 'pin_finisher_charges_no_magnetise' if action else 'magnetise_charge_at_the_meter_percent'
                checks[name] = False
                wrong.append((hit, action, 'charge', charge, want_charge))
        scaled += percent < 100 and mv > 0
    checks['some_hits_are_scaled'] = scaled > 50
    report = {'checks': checks, 'all_passed': all(checks.values()), 'hits': len(meter), 'scaled_hits': scaled,
              'examples_of_failures': [str(w) for w in wrong[:10]],
              'scope': 'Compiled ms_on_hit with MS_BALANCE for every hit entry'}
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/meter-regression.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'checks': len(checks), 'hits': len(meter), 'scaled': scaled,
                      'failed': [k for k, v in checks.items() if not v], 'all_passed': report['all_passed']}))
    assert report['all_passed'], wrong[:10]


if __name__ == '__main__':
    main()
