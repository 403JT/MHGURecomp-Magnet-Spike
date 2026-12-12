"""Live MHGURecomp verification for Beta 4:
- Issue #5 (ms_gun): spawns during marker shot, disappears cleanly in neutral (memory + screenshots)
- Issue #4A (duplicate marker orbs): survives >7s without 300-frame proxy timeout orphaning,
  zero orphaned uEffs after multiple repulsions + movement + attractions, only 1 orb visible
- Issue #4B (runtime icon patcher): verify ms-icon painted HD_cmn_icon_GSM_NOMIP in log + HUD icon
"""
import argparse, json, os, re, struct, sys, time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from repro_bugs_live import LiveSession, PROXY_VT, EFF_VT, LIVE_PROXIES_CNT
from repro_dup_orbs import inspect_eff


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--label', required=True)
    ap.add_argument('--payload-dir', required=True)
    ap.add_argument('--lang', default=None, help='Optional MHGU_LANG (e.g. es, fr, de, it, zh-CN, zh-TW, en-US)')
    ap.add_argument('--dummy-dist', type=int, default=1200)
    args = ap.parse_args()

    if args.lang:
        os.environ['MHGU_LANG'] = args.lang
    s = LiveSession(args.label, Path(args.payload_dir), quest=404, dummy_distance=args.dummy_dist, instrumented=True)
    try:
        s.ready()
        # Check icon hook fired during boot!
        icon_logs = [l for l in s.log().splitlines() if 'ms-icon:' in l]
        print('ICON LOGS:', icon_logs, flush=True)

        # Walk into Area 1 and deeper inside
        s.send('STICK_UP 600')
        s.wait(lambda: s.memory(0x1054, 1)[0] not in (0, 255), 40)
        s.send('STICK_NEUTRAL 6000')
        time.sleep(0.4)
        s.send('STICK_UP 150')
        time.sleep(2.8)
        s.send('STICK_NEUTRAL 6000\nL 8')
        time.sleep(1.0)
        s.send('RSTICK_UP 10')
        time.sleep(0.6)

        # 1. Shoot marker (ZR + A) -> capture mid-shot and post-shot!
        st0 = len(s.log())
        s.send('ZR 120')
        time.sleep(0.4)
        s.send('A 8')
        time.sleep(0.35)
        s.send('shot t0_mid_shot')
        time.sleep(2.0)
        seg = s.log()[st0:]

        gun_h_list = re.findall(r'msport: mhf effect 3415 x1 at motion \d+ f6 \(action (?:82|84),[^)]+\): ([0-9a-f]+)', seg)
        gun_h = int(gun_h_list[0], 16) if gun_h_list else 0
        gun_after = s.inspect_proxy(gun_h) if gun_h else {}
        print('ISSUE #5 GUN AT t=2.3s (NEUTRAL):', json.dumps(gun_after), flush=True)

        m_mk = re.findall(r'msport: mhf carrier 32 \(1 rows, PEL 3480\) at [^:]+: ([0-9a-f]+)', seg)
        m1_proxy = int(m_mk[0], 16) if m_mk else 0
        p1 = s.inspect_proxy(m1_proxy) if m1_proxy else {}
        m1_eff = int(p1['effs'][0]['eff'], 16) if p1.get('effs') else 0
        print('t=2.3s MARKER #1 proxy:', json.dumps(p1), flush=True)
        s.send('shot t2_one_orb_no_gun')
        time.sleep(0.5)

        # 2. Wait 5.0s stationary (total > 7.3s, well past GU's 5.0s / 300-frame proxy timeout!)
        print('Waiting 5.0s stationary (total > 7.3s, testing 300-frame timeout fix)...', flush=True)
        time.sleep(5.0)
        p1_after = s.inspect_proxy(m1_proxy) if m1_proxy else {}
        e1_after = inspect_eff(s, m1_eff) if m1_eff else {}
        print('t=7.3s MARKER #1 proxy (MUST STILL BE ALIVE!):', json.dumps(p1_after), flush=True)
        print('t=7.3s MARKER #1 uEff:', json.dumps(e1_after), flush=True)

        # 3. Do 2x Repulsion (act 66) + movement + pan camera to check for ANY duplicate/orphaned orbs!
        for rep_i in range(2):
            if rep_i == 1:
                time.sleep(5.5)
                s.send('STICK_LEFT 60')
                time.sleep(1.2)
                s.send('STICK_NEUTRAL 6000')
                time.sleep(0.5)
            s.send('ZR 80')
            time.sleep(0.35)
            s.send('B 10')
            time.sleep(2.5)
            s.send('L 8')
            time.sleep(0.6)
            s.send(f'shot after_rep_{rep_i}')
            time.sleep(0.5)

        s.send('RSTICK_RIGHT 35')
        time.sleep(0.8)
        s.send('shot pan_right')
        time.sleep(0.5)
        s.send('RSTICK_LEFT 70')
        time.sleep(1.3)
        s.send('shot pan_left')
        time.sleep(0.5)

        e1_final = inspect_eff(s, m1_eff) if m1_eff else {}
        p1_final = s.inspect_proxy(m1_proxy) if m1_proxy else {}
        live_cnt = s.u32(LIVE_PROXIES_CNT)
        print('FINAL MARKER #1 proxy (should be dead after move/repost):', json.dumps(p1_final), flush=True)
        print('FINAL MARKER #1 uEff (MUST BE DEAD — ZERO ORPHAN!):', json.dumps(e1_final), flush=True)
        print('TOTAL LIVE PROXIES:', live_cnt, flush=True)

        full_log = s.log()
        ended_self = [l for l in full_log.splitlines() if 'ended by itself' in l]
        for line in full_log.splitlines():
            if any(k in line for k in ('ms-icon:', 'PEL 3480', '3415', 'marker shot hit')):
                print('  LOG:', line, flush=True)

        checks = {
            'icon_hook_painted_2_of_2': any('painted 2/2 cells' in l for l in icon_logs),
            'gun_posted_on_shot': bool(gun_h),
            'gun_despawned_in_neutral': bool(gun_h) and not gun_after.get('alive', True),
            'marker_hit': bool(m1_proxy),
            'marker_proxy_survived_past_5s': bool(p1_after.get('alive')) and p1_after.get('proxy_state') == 1,
            'zero_ended_by_itself_reposts': len(ended_self) == 0,
            'old_marker_ueff_cleaned_up_after_repost': not e1_final.get('alive', True),
            'live_proxies_minimal': live_cnt <= 2,
        }
        s.report['checks'] = checks
        s.report['all_passed'] = all(checks.values())
        print('CHECKS:', json.dumps(checks, indent=2), flush=True)
        assert s.report['all_passed'], checks
    finally:
        s.close()


if __name__ == '__main__':
    main()
