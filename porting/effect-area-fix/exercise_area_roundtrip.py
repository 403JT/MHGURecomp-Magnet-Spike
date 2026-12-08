"""Natural round trip with NO memory writes: shoot at camp, walk into the next area (real load), shoot, walk back (second
real load), shoot. At each stop the hand piece (PEL 3415) the move posts is read from live memory: the area it carries, its
gate flag and the visible byte (proxy +0x1a4 / +0x1a0 / +0x18c), next to the engine's current area (G+0x49), the hunter's
(+0x1054) and the hunter's reusable request byte (+0x255c). Official 0.18.0 runtime, muted, disposable save.
usage: exercise_area_roundtrip.py LABEL PAYLOAD_DIR"""
import json
import re
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from area_lib import Probe

label, payload = sys.argv[1], Path(sys.argv[2])
s = Probe(label, payload_root=payload)


def walk(stick, away_from):
    s.send('STICK_%s 100000' % stick)
    t0 = time.monotonic()
    while s.areas()['global_area_0x49'] == away_from:
        if time.monotonic() - t0 > 60:
            raise RuntimeError('the walk did not change area')
        time.sleep(.3)
    s.send('STICK_NEUTRAL 6000')
    time.sleep(3.0)
    s.send('STICK_NEUTRAL 6000\nplact 1 0')
    time.sleep(1.0)


def shoot(tag):
    start = len(s.log())
    areas_before = s.areas()
    s.send('shot %s-before' % tag)
    time.sleep(.4)
    s.send('plact 10 82')
    t0 = time.monotonic()
    readings, shots = [], 0
    while time.monotonic() - t0 < 4.0:
        time.sleep(.2)
        text = s.log()[start:]
        handles = [int(m.group(1), 16) for m in re.finditer(r'msport: mhf effect 3415 x\d+ at motion [^\n]*: ([0-9a-f]+)', text)]
        if handles:
            info = s.proxy(handles[-1])
            if info:
                readings.append(info)
        if shots < 2 and time.monotonic() - t0 > .7 + .7 * shots:
            shots += 1
            s.send('shot %s-%d' % (tag, shots))
    row = {'stop': tag, 'areas_before': areas_before, 'areas_after': s.areas(), 'live_readings': len(readings),
           'proxy_area_0x1a4': sorted({r['area_0x1a4'] for r in readings}),
           'proxy_visible_0x18c': sorted({r['visible_0x18c'] for r in readings}),
           'proxy_flags_0x1a0': sorted({hex(r['flags_0x1a0']) for r in readings})}
    print(json.dumps(row), flush=True)
    s.report.setdefault('stops', []).append(row)
    s.write()
    time.sleep(1.0)
    return row


try:
    s.ready()
    a0 = s.areas()['global_area_0x49']
    shoot('camp-1')
    s.send('STICK_NEUTRAL 6000\nplact 1 0')
    time.sleep(1.0)
    walk('UP', a0)
    a1 = s.areas()['global_area_0x49']
    shoot('area1')
    s.send('STICK_NEUTRAL 6000\nplact 1 0')
    time.sleep(1.0)
    walk('DOWN', a1)
    shoot('camp-2')
    s.report['all_passed'] = True
    s.write()
except Exception as exc:
    s.report['failure'] = str(exc)
    s.write()
    raise
finally:
    s.close()
