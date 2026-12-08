"""Regression test for Issue #5 (Marker Shot Gun model lingering in neutral).

Verifies both msgun.build_efl() output and the packaged effect\\pl\\w05\\ms_gun EFL in w05.arc:
- EM17 emitter block has (t0=0, t1=32, t2=0) and flags (+0x0c) == 0 (one-shot, matching
  em001_00_500[0] rather than cm123_041[0]'s looping flag 1 that sets generator bit 28).
"""
import json
import os
import struct
import sys
from build_module import HERE, MS, ROOT

os.environ['GU_ROMFS'] = str(ROOT / 'MHGURecomp.0.14.0/Windows-MHGURecomp/data/romfs')
sys.path[:0] = [str(MS.parent.parent / 'tools'), str(MS / 'tools')]
import paths
sys.path.append(paths.GU_PY)
import arcpack, msgun
from romfs import RomFS


def inspect_efl(d):
    n, n2 = struct.unpack_from('<HH', d, 0x10)
    ent = struct.unpack_from('<4I', d, 0x30)
    em_w = ent[2]
    em_off = (em_w >> 8) + 0x30
    t0, t1, t2, flags = struct.unpack_from('<4I', d, em_off)
    return {'entries': n, 'em_type': em_w & 0xff, 't0': t0, 't1': t1, 't2': t2, 'flags': flags}


def main():
    rom = RomFS(os.environ['GU_ROMFS'])
    def gu_read(arc_rel, entry_path):
        _, es = arcpack.read(rom.read('/nativeNX/arc/' + arc_rel))
        return next(d for p, t, d in es if p == entry_path)

    built = msgun.build_efl(gu_read)
    binfo = inspect_efl(built)

    w05 = MS / 'romfs/nativeNX/arc/player/quest/w05.arc'
    _, es = arcpack.read(w05.read_bytes())
    arc_efl = next(d for p, t, d in es if p == 'effect\\pl\\w05\\ms_gun' and t == 0x6D5AE854)
    ainfo = inspect_efl(arc_efl)

    checks = {
        'built_has_1_entry': binfo['entries'] == 1,
        'built_em17_type': binfo['em_type'] == 17,
        'built_life_0_32_0': (binfo['t0'], binfo['t1'], binfo['t2']) == (0, 32, 0),
        'built_loop_flag_clear': binfo['flags'] == 0,
        'arc_matches_built': arc_efl == built,
        'arc_loop_flag_clear': ainfo['flags'] == 0,
    }
    report = {'built': binfo, 'arc': ainfo, 'checks': checks, 'all_passed': all(checks.values())}
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/gun-efl-regression.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'checks': len(checks), 'failed': [k for k, v in checks.items() if not v],
                      'all_passed': report['all_passed']}))
    assert report['all_passed'], checks


if __name__ == '__main__':
    main()
