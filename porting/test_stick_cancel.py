"""Regression: which moves the stick can walk out of, and when.

Since beta.7 every move with damage (and the aerial landing 60) can be walked out of again, but only late: from 98
frames after its last hit, never before MHF's own walk window (test_exit_windows.py checks those timings; beta.5 and
beta.6 had no walk at all on these moves). Moves without damage keep MHF's walk windows (msbuild.STICK_KEEPS); the
Triple Strike charge cannot be walked out of. This builds the command tables in memory from msbuild (as
rebuild_commands does), requires the six built archives to carry exactly those tables, and checks that every walk of a
move with damage is late (mode 2) and that no move can be left hanging (no looping pose or frame wait past its motion).
"""
import json
import os
import re
import struct
import sys

from prepare_frontier import HERE, ROOT, CONVERTER

STICK = 'plcmd_com_0x0002_000a'
ROLL = 'plcmd_com_0x0001_006e'
# the rule, written independently of msbuild: guards, evasions, form switches, repulsion, marker shots, pin releases
# and QTE animations walk at MHF's timing; the charge (34) never walks; attacks and landings (60, 74) walk late
MUST_WALK_EARLY = {66, 67, 82, 84, 90, 91, 100, 101, 102, 103, 104, 107, 108, 112, 113, 116, 117, 156, 158}
MUST_WALK_LATE = {0, 4, 26, 28, 29, 32, 54, 60, 74, 105, 152, 157}
CODE_HITS = {57, 76, 77, 152, 154, 155, 159, 160, 161, 162}     # moves whose damage the module spawns in code


def listof(v):
    return v if isinstance(v, list) else [v] if v else []


def main():
    os.environ['GU_ROMFS'] = str(ROOT / 'MHGURecomp.0.14.0/Windows-MHGURecomp/data/romfs')
    spike = CONVERTER / 'weapons/magnet_spike'
    sys.path[:0] = [str(CONVERTER / 'tools'), str(spike / 'tools')]
    import arcpack
    import msact
    import msbuild
    import xfs

    source = (spike / 'gen/ms_data.inc').read_text(encoding='utf-8')
    pairs = [tuple(map(int, x)) for x in re.findall(
        r'\{(\d+),\s*(\d+)\}', source.split('static const struct ms_pair ms_pairs[] = {', 1)[1].split('};', 1)[0])]
    msbuild.PAIRS.clear()
    msbuild.PAIRS.update({p: i for i, p in enumerate(pairs)})
    data = (CONVERTER / 'dump/mhf/zz/mhfdat.dec.prefix.bin').read_bytes()
    acts = msact.actions(data)
    msbuild.MODES.update(msact.modes(data))
    msbuild.ACTIONS[:] = [n for n, a in enumerate(acts)
                          if a['steps'] and all(k <= 2 or m // 1000 == 1 for k, m, *_ in a['steps'])]
    commands, table, index, _ = msbuild.build_commands(acts, msbuild.gu_arc('player/quest/w00_m0.arc'))
    for k in range(6):                                  # the files the game loads carry exactly these tables
        entries = arcpack.read((spike / f'romfs/nativeNX/arc/player/quest/w05_m{k}.arc').read_bytes())[1]
        built = [d for p, t, d in entries if t == msbuild.T_TBL]
        assert built == [table], f'w05_m{k}.arc does not hold the rebuilt command tables (run rebuild_commands.py)'
    tables = xfs.parse(table)['TblList']['mpArray']
    paths = [[r['CmdBase'][1] for r in listof(t['Command']['mpArray'])] for t in tables]
    names = [[p.split('\\')[-1] for p in row] for row in paths]
    parsed = {p: xfs.parse(b) for p, b in commands.items()}
    keeps = msbuild.STICK_KEEPS
    had = {a for a in msbuild.ACTIONS if any(c['input'] == 1 for c in acts[a]['cancels'])}

    # moves that deal damage, from the generated hit list
    damaging = CODE_HITS | {105, 157} | {a for a in msbuild.ACTIONS if any(e[5] == 3 for e in acts[a]['events'])}
    for line in (spike / 'gen/report.txt').read_text(encoding='utf-8').splitlines():
        m = re.match(r'hit\s+\d+: .*?action\s+(\d+)', line)
        if m:
            damaging.add(int(m[1]))
    assert len(damaging) > 100, 'hit list not read'

    steps = {}
    for fields, no in re.findall(r'\{([^}]+)\},\s*/\* (\d+):',
                                 source.split('static const struct ms_step ms_steps[] = {', 1)[1].split('};', 1)[0]):
        steps.setdefault(int(no), []).append([int(v) for v in fields.split(',')])
    bank = next(d for p, t, d in arcpack.read((spike / 'romfs/nativeNX/arc/player/quest/w05.arc').read_bytes())[1]
                if p == 'player\\mot\\w05\\w05' and d[:4] == b'LMT\0')

    def loops_forever(step, seen=()):
        kind, slot, frame, loops = step[0], step[1], step[4], step[5]
        if kind <= 2:                                   # the module goes to action `slot` (ms_act.c start_step)
            return slot in seen or slot not in steps or any(loops_forever(s, seen + (slot,)) for s in steps[slot])
        if kind not in (3, 4):
            return True
        offset = struct.unpack_from('<I', bank, 8 + 4 * slot)[0]
        if not offset:
            return True
        _, _, frames, loop = struct.unpack_from('<IIIi', bank, offset)
        if kind == 4:
            return frame >= frames                      # a frame the motion never reaches
        return loop >= 0 and loops <= 1                 # a looping pose ends only after a counted number of loops

    walks = {a for a in msbuild.ACTIONS
             if any(STICK in names[index[(a, k)]] for k in range(len(acts[a]['steps'])))}
    late = {}
    for t in msbuild.WINDOW_TABLES:
        for c, x in zip(t['cancels'], t['exits']):
            if c['input'] == 1:
                late.setdefault(t['action'], set()).add(x[0])
    walk_damaging = walks - keeps
    gated = {a for a in msbuild.ACTIONS for k in range(len(acts[a]['steps']))
             if STICK in names[index[(a, k)]] and a not in keeps
             and not any(t['action'] == a and t['step'] == k for t in msbuild.WINDOW_TABLES)}
    stuck = [(a, k) for a in msbuild.ACTIONS if a in had and a not in keeps
             for k, step in enumerate(steps[a]) if loops_forever(step)]
    foreign = sorted({(a, names[index[(a, k)]][i]) for a in msbuild.ACTIONS if a not in walks
                      for k in range(len(acts[a]['steps'])) for i, path in enumerate(paths[index[(a, k)]])
                      if not (parsed[path]['act_st'] == 0x10 or names[index[(a, k)]][i] == ROLL)})
    checks = {
        'listed_moves_without_damage_still_walk': MUST_WALK_EARLY <= walks,
        'listed_attacks_and_landings_walk_late': MUST_WALK_LATE <= walk_damaging,
        'every_move_with_a_walk_in_mhf_but_the_charge_walks': walks == had - {34},
        'charge_cannot_be_walked_out_of': 34 in had and 34 not in walks,
        'every_walk_of_a_move_with_damage_is_late': all(late.get(a) == {2} for a in walk_damaging),
        'late_walks_are_only_in_gated_tables': not gated,
        'moves_without_damage_keep_mhf_timing': all(late.get(a, {0}) == {0} for a in walks & keeps),
        'no_damaging_move_is_exempt': not (damaging & keeps),
        'moves_without_walk_offer_only_weapon_moves_and_the_roll': not foreign,
        'every_affected_move_ends_on_its_own': not stuck,
        'many_moves_walk_late': len(walk_damaging) > 100,
        'drawn_idle_and_walk_still_walk': all(STICK in names[n] for n in (0, 1)),
    }
    report = {'checks': checks, 'moves_walking_late': sorted(walk_damaging), 'ungated': sorted(gated),
              'foreign_commands': foreign, 'walking_moves': sorted(walks),
              'damaging_exempt': sorted(damaging & keeps), 'stuck': stuck, 'all_passed': all(checks.values())}
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/stick-cancel-regression.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'checks': len(checks), 'moves_walking_late': len(walk_damaging),
                      'failed': [k for k, v in checks.items() if not v], 'all_passed': report['all_passed']}))
    assert report['all_passed'], checks


if __name__ == '__main__':
    main()
