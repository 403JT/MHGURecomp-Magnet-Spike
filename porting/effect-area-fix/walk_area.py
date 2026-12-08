"""Walk the hunter with the stick and log position and the area bytes until the area changes (real scene load).
usage: walk_area.py LABEL PAYLOAD_DIR STICK [SECONDS]   STICK = UP | DOWN | LEFT | RIGHT (a control-file stick command)"""
import json
import struct
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from area_lib import Probe

label, payload, stick = sys.argv[1], Path(sys.argv[2]), sys.argv[3]
seconds = float(sys.argv[4]) if len(sys.argv) > 4 else 90
s = Probe(label, payload_root=payload)
rows = []
try:
    s.ready()
    g = s.g()
    s.send('STICK_%s 100000' % stick)
    t0 = time.monotonic()
    changed_at = None
    while time.monotonic() - t0 < seconds:
        time.sleep(.5)
        a = s.areas()
        pos = struct.unpack('<3f', s.memory(0x40, 12))
        row = {'t': round(time.monotonic() - t0, 1), 'pos': [round(v) for v in pos], 'G49': a['global_area_0x49'],
               'p1054': a['hunter_0x1054'], 'req255c': a['request_0x255c']}
        rows.append(row)
        print(json.dumps(row), flush=True)
        if a['global_area_0x49'] != 0 and changed_at is None:
            changed_at = time.monotonic()
        if changed_at and time.monotonic() - changed_at > 12:
            break
    s.send('STICK_NEUTRAL 6000')
    s.report['walk'] = rows
    s.write()
finally:
    s.close()
