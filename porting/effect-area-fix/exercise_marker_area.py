"""The magnetic marker after a REAL area change (instrumented 0.18.0 build with the built-in held-monster fixture, muted).

Same flow as the Glaive-aim target test: quest 404, a held Volvidon 12 m ahead. At camp the hunter fires one ordinary
marker shot at nothing (ZR + A: the hand piece it posts stamps the hunter's reusable effect request with camp's area), walks
into the next area (a real scene load), raises the view and fires ordinary marker shots at the monster. For the marker's
effect proxies (the module's "mhf carrier ... : handle" log) the proxy's own area, gate flag and visible byte are read from
live memory. Screenshots are taken for reference.
"""
import argparse
import json
import re
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from area_lib import Probe


def carriers(text):
    """PEL id -> first handle of each carrier set the module logged"""
    out = {}
    for m in re.finditer(r'msport: mhf carrier (\d+) \((\d+) rows, PEL (\d+)\) at (-?\d+) (-?\d+) (-?\d+): ([0-9a-f]+)', text):
        out.setdefault(int(m.group(3)), int(m.group(7), 16))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--label', required=True)
    ap.add_argument('--payload-dir', required=True)
    ap.add_argument('--no-camp-shot', action='store_true', help='skip the natural shot at camp (request byte stays 0xfe)')
    ap.add_argument('--impact', action='store_true', help='switch to the Impact form (MINUS) in the new area before shooting')
    args = ap.parse_args()
    s = Probe(args.label, quest=404, dummy_distance=1200, instrumented=True, payload_root=Path(args.payload_dir))
    try:
        s.ready()
        s.report['camp'] = s.areas()
        if not args.no_camp_shot:
            s.send('ZR 150')
            time.sleep(.6)
            s.send('A 8')
            time.sleep(3.5)
            s.report['after_camp_shot'] = s.areas()
        s.send('STICK_UP 600')
        s.wait(lambda: s.memory(0x1054, 1)[0] not in (0, 255), 40)
        s.send('STICK_NEUTRAL 6000\nL 8')
        time.sleep(1.3)
        s.report['after_load'] = s.areas()
        s.send('RSTICK_UP 10')
        time.sleep(.7)
        if args.impact:
            s.send('MINUS 8')
            time.sleep(2.5)
        hits, rows = 0, []
        for attempt in range(3):
            start = len(s.log())
            s.send('ZR 150')
            time.sleep(.6)
            s.send('A 8')
            t0 = time.monotonic()
            seen, readings = {}, {}
            while time.monotonic() - t0 < 3.2:
                time.sleep(.12)
                for pid, h in carriers(s.log()[start:]).items():
                    seen.setdefault(pid, h)
                for pid, h in seen.items():
                    info = s.proxy(h)
                    if info:
                        readings.setdefault(pid, []).append(info)
            text = s.log()[start:]
            hit = 'marker shot hit monster' in text
            hits += hit
            s.send('shot %s-%d' % (args.label, attempt))
            time.sleep(1.5)
            rows.append({'attempt': attempt, 'hit': hit, 'carriers': {str(k): hex(v) for k, v in seen.items()},
                         'live_readings': {str(k): len(v) for k, v in readings.items()},
                         'area_0x1a4': {str(k): sorted({i['area_0x1a4'] for i in v}) for k, v in readings.items()},
                         'visible_0x18c': {str(k): sorted({i['visible_0x18c'] for i in v}) for k, v in readings.items()},
                         'flags_0x1a0': {str(k): sorted({hex(i['flags_0x1a0']) for i in v}) for k, v in readings.items()}})
            s.report['marker_attempts'] = rows
            s.report['after_attempt_%d' % attempt] = s.areas()
            s.write()
            print(json.dumps(rows[-1]), flush=True)
            if hit:
                break
        s.report['hits'] = hits
        s.report['all_passed'] = hits >= 1
        s.write()
    except Exception as exc:
        s.report['failure'] = str(exc)
        s.write()
        raise
    finally:
        s.close()


if __name__ == '__main__':
    main()
