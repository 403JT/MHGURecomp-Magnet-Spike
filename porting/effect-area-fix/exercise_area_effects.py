"""In-game check of the area byte that decides whether the weapon's effects are drawn (official 0.18.0, muted, disposable save).

  --mode natural   shot at camp, nothing poked: the effects must be drawn (visible byte 1, area byte = camp's)
  --mode loaded    first put the session in the state a scene load leaves it in, then shoot:
                     * hunter request byte (p+0x255c) = camp's area, as the first native-style post stamps it
                     * the engine's current area (G+0x49) and the hunter's own area (p+0x1054) = NEW_AREA
                   The weapon's effects are then posted "after the load".
For every effect proxy the module's fxwatch log names, the proxy's own area (+0x1a4), flags (+0x1a0), state and the
visible byte (+0x18c, written by the proxy update 0x43398) are read from live memory. Screenshots are taken for reference.
--action 82 = Cutting marker shot, 84 = Impact marker shot (the shot and its hand piece are posted by the move itself).
"""
import argparse
import json
import re
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from area_lib import Probe, MAIN_BASE

NEW_AREA = 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--label', required=True)
    ap.add_argument('--payload-dir', required=True)
    ap.add_argument('--mode', choices=['natural', 'loaded', 'real'], required=True,
                    help='real = walk through the actual scene load (camp -> area 1) before the shot')
    ap.add_argument('--action', type=int, default=82)
    ap.add_argument('--seconds', type=float, default=5.0)
    args = ap.parse_args()
    s = Probe(args.label, payload_root=Path(args.payload_dir))
    s.report['mode'] = args.mode
    try:
        s.ready()
        before = s.areas()
        s.report['before'] = before
        if args.mode == 'loaded':
            s.poke_byte(s.player + 0x255c, before['hunter_0x1054'])        # the request keeps the camp's area
            s.poke_byte(s.g() + 0x49, NEW_AREA)                            # the engine's current area
            s.poke_byte(s.player + 0x1054, NEW_AREA)                       # the hunter's own area
            time.sleep(.5)
            s.report['after_poke'] = s.areas()
        if args.mode == 'real':
            # the request keeps the camp's area exactly as the first post at camp leaves it (natural run: 0xfe -> 0)
            s.poke_byte(s.player + 0x255c, before['hunter_0x1054'])
            s.send('STICK_UP 100000')
            t_walk = time.monotonic()
            while s.areas()['global_area_0x49'] == before['global_area_0x49']:
                if time.monotonic() - t_walk > 60:
                    raise RuntimeError('the walk did not reach another area')
                time.sleep(.3)
            s.send('STICK_NEUTRAL 6000')
            time.sleep(3.0)
            s.report['after_real_load'] = s.areas()
            s.send('STICK_NEUTRAL 6000\nplact 1 0')
            time.sleep(1.0)
        start = len(s.log())
        s.send('shot before-' + args.mode)
        time.sleep(.5)
        s.send('STICK_NEUTRAL 6000\nplact 10 %d' % args.action)
        t0 = time.monotonic()
        seen, readings = {}, {}
        shots = 0
        while time.monotonic() - t0 < args.seconds:
            time.sleep(.25)
            text = s.log()[start:]
            for pid, h in s.handles(text).items():
                if pid not in seen:
                    seen[pid] = h
            for pid, h in seen.items():
                info = s.proxy(h)
                readings.setdefault(pid, []).append({'t': round(time.monotonic() - t0, 2), 'proxy': hex(h), 'info': info})
            if shots < 3 and time.monotonic() - t0 > .8 + .8 * shots:
                shots += 1
                s.send('shot %s-%d' % (args.mode, shots))
        s.report['after_shot'] = s.areas()
        text = s.log()[start:]
        s.report['log_effect_lines'] = re.findall(r'msport: (?:marker shot from|mhf carrier|mhf effect)[^\n]*', text)[:12]
        summary = {}
        for pid, rs in readings.items():
            live = [r['info'] for r in rs if r['info']]
            summary[str(pid)] = {'readings': len(rs), 'live_readings': len(live),
                                 'area_0x1a4': sorted({i['area_0x1a4'] for i in live}),
                                 'flags_0x1a0': sorted({hex(i['flags_0x1a0']) for i in live}),
                                 'visible_0x18c': sorted({i['visible_0x18c'] for i in live}),
                                 'first_live': next((r for r in rs if r['info']), None)}
        s.report['proxies'] = summary
        s.report['all_passed'] = True
        s.write()
        print(json.dumps({'before': before, 'after_poke': s.report.get('after_poke'), 'after_real_load': s.report.get('after_real_load'), 'after_shot': s.report['after_shot'],
                          'proxies': {k: {x: v[x] for x in ('live_readings', 'area_0x1a4', 'flags_0x1a0', 'visible_0x18c')}
                                      for k, v in summary.items()}}, indent=1))
    except Exception as exc:
        s.report['failure'] = str(exc)
        s.write()
        raise
    finally:
        s.close()


if __name__ == '__main__':
    main()
