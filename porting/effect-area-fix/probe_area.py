"""Step 1: read the area bytes of an unmodified beta.1 session at camp (no poking, no shots)."""
import json
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from area_lib import Probe, HERE

label, payload = sys.argv[1], Path(sys.argv[2])
s = Probe(label, payload_root=payload)
try:
    s.ready()
    out = {'at_camp': s.areas()}
    print(json.dumps(out, indent=1), flush=True)
    s.report['probe'] = out
    s.write()
finally:
    s.close()
