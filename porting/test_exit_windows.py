"""beta.7 exit windows (user decisions 2026-11-27): when a move can be left, measured from its last hit.

Checks, against an independent statement of the rules below:
  - the built command data: every move with damage gets the walk (from 98 frames after its last hit, and never before
    MHF's own walk window), every other move with damage but the combo ends gets its rolls / evasions from 29 frames
    and its follow-up attacks from 27 frames (or MHF's window if earlier); guards, the charge and moves without damage
    are as MHF; the walk is offered only by tables the runtime gates (a native table would let it through at once)
  - the compiled ARM gate: for every rule, input buffering and transition open exactly at those frames
"""
import json
import os
import re
import struct
import sys

from prepare_frontier import HERE, ROOT, CONVERTER
from test_runtime import PLAYER
from test_cancel_windows import NativeGU, compile_test
from build_cancel_windows import generate

STICK = 'plcmd_com_0x0002_000a'
ROLL_DELAY, CHAIN_DELAY, WALK_DELAY = 29, 27, 98
EVADES = {0, 8, 10, 17, 23, 24}                 # roll, magnetic evasions, retreat slash, attract / repel
ATTACKS = {2, 3, 4, 5, 6, 7, 9, 22}             # the next attack
GUARD, STICK_INPUT = 13, 1
FINISHERS = {4, 10, 26, 28, 29, 35, 36, 60, 74, 105, 157}
UTILITY = {42, 46, 55, 56, 64, 65, 66, 67, 70, 75, 82, 84, 90, 91, 92, 93, 100, 101, 102, 103, 104, 107, 108, 112,
           113, 116, 117, 156, 158}             # no damage: MHF's walk windows
AIRBORNE = {59, 73, 94, 97, 98}
CHARGE = 34
# hits the module spawns that exits are timed from: the Magnetic Shock 5 x 3 (the last spot, in step 1). Not timed
# from: the 57 / 76 / 77 Guard Counter specials (with the event hits) and the 152 / 154 / 155 Finishing Slash special
# (beta.7.5: f38 of the swing, after their f28 hit; checked below to come before any exit)
CODE_HITS = {57: None, 76: None, 77: None, 152: None, 154: None, 155: None,
             159: (1, 77), 160: (1, 77), 161: (1, 78), 162: (1, 78)}
FINISHING_SLASHES, OWN_HIT, EXTRA_HIT = (152, 154, 155), 28, 38
HIT_STOP = 12                                   # more than the 6-10 game frames measured on their own hit


def listof(v):
    return v if isinstance(v, list) else [v] if v else []


def passed(t, step, loop, frame):
    """MHF's time predicate (0x10a68090) for a player in 0-based step `step`"""
    ts, kind, _cond, tframe, tloop = t
    if step != ts:
        return step > ts
    if kind == 1:
        return True
    if kind == 2:
        return False
    if loop != tloop:
        return loop > tloop
    return frame >= tframe


def main():
    status = generate()
    sys.path[:0] = [str(CONVERTER / 'tools'), str(CONVERTER / 'weapons/magnet_spike/tools')]
    os.environ['GU_ROMFS'] = str(ROOT / 'MHGURecomp.0.14.0/Windows-MHGURecomp/data/romfs')
    import arcpack
    import msact
    import msbuild
    import xfs
    data = (CONVERTER / 'dump/mhf/zz/mhfdat.dec.prefix.bin').read_bytes()
    acts = msact.actions(data)
    source = (CONVERTER / 'weapons/magnet_spike/gen/ms_data.inc').read_text(encoding='utf-8')
    commands, table, index, _ = msbuild.build_commands(acts, msbuild.gu_arc('player/quest/w00_m0.arc'))
    names = [[r['CmdBase'][1].split('\\')[-1] for r in listof(t['Command']['mpArray'])]
             for t in xfs.parse(table)['TblList']['mpArray']]
    windows = msbuild.WINDOW_TABLES
    by_action = {}
    for t in windows:
        by_action.setdefault(t['action'], []).append(t)
    checks, failures = {}, []

    def check(name, ok, detail=None):
        checks[name] = checks.get(name, True) and bool(ok)
        if not ok:
            failures.append((name, detail))

    check('delays_are_the_decided_ones', status['exit_delays'] == {'roll': ROLL_DELAY, 'chain': CHAIN_DELAY,
                                                                   'walk': WALK_DELAY}, status['exit_delays'])
    damage = {a for a in msbuild.ACTIONS if a in CODE_HITS or any(e[5] in (3, 43, 44) for e in acts[a]['events'])}
    walkers = {a for a in msbuild.ACTIONS if any(c['input'] == STICK_INPUT for c in acts[a]['cancels'])
               and a not in UTILITY and a != CHARGE}
    check('walking_moves_all_deal_damage_or_land', walkers - damage == {60}, sorted(walkers - damage))
    check('many_moves_walk', len(walkers) == 110, len(walkers))

    def last_hit(a):
        hits = [((e[0], 1, 0, 0, 0) if e[1] == 1 else (e[0], 0, 0, e[3], e[4]))
                for e in acts[a]['events'] if e[5] in (3, 43, 44)]
        if CODE_HITS.get(a):
            step, frame = CODE_HITS[a]
            hits.append((step, 0, 0, frame, 0))
        if not hits:
            return (0, 1, 0, 0, 0)
        return max(hits, key=lambda h: (h[0], -1 if h[1] == 1 else h[4], -1 if h[1] == 1 else h[3]))

    rules = 0
    for a in msbuild.ACTIONS:
        k = len(acts[a]['steps'])
        offers_walk = [j for j in range(k) if STICK in names[index[(a, j)]]]
        if a in walkers:
            check('walk_offered_in_every_step', offers_walk == list(range(k)), (a, offers_walk))
            check('walk_only_in_gated_tables', {t['step'] for t in by_action.get(a, [])} >= set(offers_walk), a)
            check('walk_is_the_last_command', all(names[index[(a, j)]][-1] == STICK for j in offers_walk), a)
        elif a not in UTILITY:
            check('no_walk_elsewhere', not offers_walk, a)
        for t in by_action.get(a, []):
            for c, (mode, when, delay) in zip(t['cancels'], t['exits']):
                inp = c['input']
                want = (0, None, 0)
                if inp == STICK_INPUT:
                    if a in walkers:
                        want = (2, last_hit(a), WALK_DELAY)
                elif a in damage and a not in FINISHERS and a not in AIRBORNE:
                    if inp in EVADES or c['next'] in (202, 203):
                        want = (1, last_hit(a), ROLL_DELAY)
                    elif inp in ATTACKS:
                        want = (1, last_hit(a), CHAIN_DELAY)
                    else:
                        check('only_guards_and_holds_keep_mhf_timing', inp in (GUARD, 15, 20), (a, inp))
                ok = mode == want[0] and (not mode or (tuple(when) == want[1] and delay == want[2]))
                check('every_cancel_follows_the_rule', ok, (a, inp, c['next'], (mode, when, delay), want))
                rules += 1
        if a in walkers or (a in damage and a not in FINISHERS and a not in AIRBORNE and
                            any(c['input'] in EVADES | ATTACKS for c in acts[a]['cancels'])):
            check('moves_with_rules_are_gated', a in by_action, a)
    # every exit time is a frame its step's motion reaches (a later frame would only pass at the next step)
    steps = {}
    for fields, no in re.findall(r'\{([^}]+)\},\s*/\* (\d+):',
                                 source.split('static const struct ms_step ms_steps[] = {', 1)[1].split('};', 1)[0]):
        steps.setdefault(int(no), []).append([int(v) for v in fields.split(',')])
    bank = next(d for p, t, d in arcpack.read(
        (CONVERTER / 'weapons/magnet_spike/romfs/nativeNX/arc/player/quest/w05.arc').read_bytes())[1]
        if p == 'player\\mot\\w05\\w05' and d[:4] == b'LMT\0')
    unreached = []
    for a, tables in by_action.items():
        for mode, when, _ in tables[0]['exits']:
            if mode and when[1] == 0:
                kind, slot, _, _, wait = steps[a][when[0]][:5]
                offset = struct.unpack_from('<I', bank, 8 + 4 * slot)[0]
                frames = struct.unpack_from('<IIIi', bank, offset)[2] if offset else 0
                # kind 3 plays to the motion's end, kind 4 until its own wait frame
                if kind not in (3, 4) or when[3] > (frames if kind == 3 else wait):
                    unreached.append((a, when, kind, frames, wait))
    check('every_exit_time_is_reached_in_its_step', not unreached, sorted(set(unreached))[:8])
    # the Finishing Slashes can't be left before their extra hit: MHF's own windows open after f38 of the swing, and
    # an earlier exit waits longer than the 10 frames from their own hit to it plus that hit's hit stop
    for a in FINISHING_SLASHES:
        for c in acts[a]['cancels']:
            at_step, kind, _, at_frame, _ = c['go'][0]
            check('mhfs_windows_follow_the_extra_hit', at_step == 1 and (kind == 2 or (kind == 0 and
                  at_frame > EXTRA_HIT)), (a, c['input'], c['go'][0]))
        for t in by_action[a]:
            for mode, when, delay in t['exits']:
                check('earlier_exits_follow_the_extra_hit', not mode or (tuple(when) == (1, 0, 0, OWN_HIT, 0)
                      and delay >= EXTRA_HIT - OWN_HIT + HIT_STOP), (a, mode, when, delay))
    check('charge_has_no_walk', not any(STICK in names[index[(CHARGE, j)]]
                                        for j in range(len(acts[CHARGE]['steps']))))
    check('combo_ends_have_no_earlier_roll_or_attack', all(
        mode != 1 for a in FINISHERS for t in by_action.get(a, []) for mode, _, _ in t['exits']))

    # ------------------------------------------------------------ the compiled gate, rule by rule
    e = NativeGU(compile_test())
    first_rule, base = {}, 0
    for t in windows:
        if t['action'] not in first_rule:
            first_rule[t['action']] = base
            base += len(t['cancels'])
    gated = 0
    for a, tables in by_action.items():
        steps = {t['step']: t for t in tables}
        for ci, (c, (mode, when, delay)) in enumerate(zip(tables[0]['cancels'], tables[0]['exits'])):
            if not mode:
                continue
            ri = first_rule[a] + ci
            hit_step = when[0]
            frame = 0 if when[1] == 1 else when[3]
            table = steps[hit_step]
            if ci not in table['rows']:
                check('every_rule_has_a_row', False, (a, ci, hit_step))
                continue
            row = table['rows'].index(ci)
            (bs, bk, _, bf, _), (gs, gk, _, gf, _) = c['buf'][0], c['go'][0]
            lead = max(0, min(delay, gf - bf)) if mode == 1 and bs == gs and bk == 0 and gk == 0 else 0
            for phase, orig_t, close_t in ((0, c['buf'][0], c['buf'][1]), (2, c['go'][0], c['go'][1])):
                state = (a, hit_step + 1, when[4], frame)
                wait = delay - (lead if phase == 0 else 0)          # frames after the hit it opens
                orig = passed(orig_t, hit_step, when[4], frame)
                closed = passed(close_t, hit_step, when[4], frame)
                e.call('ms_cancel_windows_reset', PLAYER)
                e.clock(*state)
                e.call('fixture_clock', 1000)                       # the hit passes now (clock 10.00)
                check('gate_sees_the_hit', e.call('fixture_time', PLAYER, ri, 4) == 1, (a, ci))
                opened = e.query(row, phase)
                late_at = (1000 + wait * 100, 1000 + wait * 100 - 1)
                if mode == 1:
                    check('closed_or_open_as_mhf_at_the_hit',
                          opened == (1, int((orig or wait == 0) and not closed)), (a, ci, phase, opened))
                    if wait:
                        e.call('fixture_clock', late_at[1])
                        check('earlier_exit_not_before_its_frame',
                              e.query(row, phase) == (1, int(orig and not closed)), (a, ci, phase))
                    e.call('fixture_clock', late_at[0])
                    check('earlier_exit_opens_on_its_frame', e.query(row, phase) == (1, int(not closed)),
                          (a, ci, phase))
                else:
                    check('walk_closed_at_the_hit', opened == (1, 0), (a, ci, phase, opened))
                    e.call('fixture_clock', late_at[1])
                    check('walk_closed_one_frame_early', e.query(row, phase) == (1, 0), (a, ci, phase))
                    e.call('fixture_clock', late_at[0])
                    check('walk_waits_for_mhfs_window_too', e.query(row, phase) == (1, int(orig and not closed)),
                          (a, ci, phase))
                    if not orig:                                    # move on to MHF's own window: now it opens
                        os_, kind, _, f, lp = orig_t
                        if kind != 2 and os_ in steps and ci in steps[os_]['rows']:
                            e.clock(a, os_ + 1, lp, 0 if kind == 1 else f)
                            r2 = steps[os_]['rows'].index(ci)
                            shut = passed(close_t, os_, lp, 0 if kind == 1 else f)
                            check('walk_opens_with_mhfs_window', e.query(r2, phase) == (1, int(not shut)),
                                  (a, ci, phase, os_, f))
            gated += 1
    check('every_exit_rule_was_run', gated == status['exit_rules']['earlier_rolls_and_follow_ups']
          + status['exit_rules']['late_walks'], (gated, status['exit_rules']))
    check('input_leads_match', sum(1 for t in by_action.values() for c, (m, _, d) in zip(t[0]['cancels'], t[0]['exits'])
                                    if m == 1 and c['buf'][0][:2] == (c['go'][0][0], 0) and c['go'][0][1] == 0
                                    and min(d, c['go'][0][3] - c['buf'][0][3]) > 0)
          == status['exit_rules']['early_exits_that_keep_an_input_lead'])
    report = {'checks': checks, 'all_passed': all(checks.values()), 'walking_moves': sorted(walkers),
              'cancel_rows_checked': rules, 'gated_rules_run': gated,
              'failures': [str(f) for f in failures[:40]],
              'scope': 'Built command data against an independent statement of the beta.7 rules; compiled ARM gate '
                       'with the original MHF time predicate'}
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/exit-window-regression.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'checks': len(checks), 'rules_run': gated, 'failed': [k for k, v in checks.items() if not v],
                      'examples': report['failures'][:4], 'all_passed': report['all_passed']}))
    assert report['all_passed'], failures[:10]


if __name__ == '__main__':
    main()
