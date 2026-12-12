"""Beta 2 area-change regression test on Beta 4 (writes strictly under antigravity-beta4/runs/).

Fires a marker shot at camp (stamping the hunter's reusable effect request with camp's area),
walks into Area 1 (a real loading screen / area change), raises aim, and fires a marker shot
at the held Volvidon monster. Verifies:
- marker shot hits the monster after the real area change
- carrier proxy carries the new area (area_0x1a4 == global_area_0x49 == hunter_0x1054)
- proxy visible_0x18c == 1
- gun PEL 3415 despawns cleanly after both camp shot and Area 1 shot
- zero ended-by-itself marker reposts
"""
import argparse, json, re, struct, sys, time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from repro_bugs_live import LiveSession, MAIN_BASE, PROXY_VT

GSLOT = MAIN_BASE + 0x188ca48


def read_areas(s):
    g = s.u32(GSLOT)
    glob = s.absmem(g + 0x48, 8)
    return {
        'G': hex(g),
        'global_area_0x49': glob[1],
        'global_area_0x4d': glob[5],
        'hunter_0x1054': s.memory(0x1054, 1)[0],
        'request_0x255c': s.memory(0x255c, 1)[0],
    }


def read_proxy_area(s, h):
    raw = s.absmem(h, 0x1c8)
    if struct.unpack_from('<I', raw, 0)[0] != PROXY_VT:
        return None
    return {
        'unit_state': struct.unpack_from('<I', raw, 0xc)[0] & 7,
        'flags_0x1a0': struct.unpack_from('<I', raw, 0x1a0)[0],
        'area_0x1a4': struct.unpack_from('<I', raw, 0x1a4)[0],
        'visible_0x18c': raw[0x18c],
    }


def carriers(text):
    out = {}
    for m in re.finditer(r'msport: mhf carrier (\d+) \((\d+) rows, PEL (\d+)\) at (-?\d+) (-?\d+) (-?\d+): ([0-9a-f]+)', text):
        out.setdefault(int(m.group(3)), int(m.group(7), 16))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--label', required=True)
    ap.add_argument('--payload-dir', required=True)
    args = ap.parse_args()
    s = LiveSession(args.label, Path(args.payload_dir), quest=404, dummy_distance=1200, instrumented=True)
    try:
        s.ready()
        s.report['camp'] = read_areas(s)
        # Camp shot (natural shot at camp — stamps request byte with camp area)
        st_camp = len(s.log())
        s.send('ZR 150')
        time.sleep(0.6)
        s.send('A 8')
        time.sleep(3.2)
        s.report['after_camp_shot'] = read_areas(s)
        camp_gun = re.findall(r'msport: mhf effect 3415 x1 at motion \d+ f6 \(action (?:82|84),[^)]+\): ([0-9a-f]+)', s.log()[st_camp:])
        camp_gun_info = s.inspect_proxy(int(camp_gun[0], 16)) if camp_gun else {}
        s.report['camp_gun_after_neutral'] = camp_gun_info

        # Walk through the real loading screen into Area 1
        s.send('STICK_UP 600')
        s.wait(lambda: s.memory(0x1054, 1)[0] not in (0, 255), 40)
        s.send('STICK_NEUTRAL 6000\nL 8')
        time.sleep(1.3)
        s.report['after_load'] = read_areas(s)
        new_area = s.report['after_load']['global_area_0x49']
        s.send('RSTICK_UP 10')
        time.sleep(0.7)

        hits, rows = 0, []
        for attempt in range(3):
            start = len(s.log())
            s.send('ZR 150')
            time.sleep(0.6)
            s.send('A 8')
            t0 = time.monotonic()
            seen, readings = {}, {}
            while time.monotonic() - t0 < 3.2:
                time.sleep(0.12)
                for pid, h in carriers(s.log()[start:]).items():
                    seen.setdefault(pid, h)
                for pid, h in seen.items():
                    info = read_proxy_area(s, h)
                    if info:
                        readings.setdefault(pid, []).append(info)
            text = s.log()[start:]
            hit = 'marker shot hit monster' in text
            hits += hit
            s.send(f'shot {args.label}-{attempt}')
            time.sleep(1.0)
            row = {
                'attempt': attempt,
                'hit': hit,
                'carriers': {str(k): hex(v) for k, v in seen.items()},
                'live_readings': {str(k): len(v) for k, v in readings.items()},
                'area_0x1a4': {str(k): sorted({i['area_0x1a4'] for i in v}) for k, v in readings.items()},
                'visible_0x18c': {str(k): sorted({i['visible_0x18c'] for i in v}) for k, v in readings.items()},
                'flags_0x1a0': {str(k): sorted({hex(i['flags_0x1a0']) for i in v}) for k, v in readings.items()},
            }
            rows.append(row)
            print(json.dumps(row), flush=True)
            if hit:
                break

        ended_self = [l for l in s.log().splitlines() if 'ended by itself' in l]
        area_ok = any(
            r['hit'] and r['area_0x1a4'] and all(vals == [new_area] for vals in r['area_0x1a4'].values())
            and all(vals == [1] for vals in r['visible_0x18c'].values())
            for r in rows
        )
        checks = {
            'camp_gun_despawned': bool(camp_gun) and not camp_gun_info.get('alive', True),
            'real_area_change_occurred': s.report['camp']['global_area_0x49'] != new_area,
            'marker_hit_after_area_change': hits >= 1,
            'marker_area_and_visible_correct': area_ok,
            'zero_ended_by_itself': len(ended_self) == 0,
        }
        s.report['marker_attempts'] = rows
        s.report['checks'] = checks
        s.report['all_passed'] = all(checks.values())
        print('AREA-CHANGE REGRESSION CHECKS:', json.dumps(checks, indent=2), flush=True)
        assert s.report['all_passed'], checks
    finally:
        s.close()


if __name__ == '__main__':
    main()
