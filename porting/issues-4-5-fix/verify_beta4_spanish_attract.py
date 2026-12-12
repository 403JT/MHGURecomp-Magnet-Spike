"""Live MHGURecomp verification in SPANISH (MHGU_LANG=es) with Attraction (d=1800) + Repulsion + Status/Equipment UI:
- Issue #4B (Spanish icon): confirms ms-icon paints spa\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP (2/2 cells),
  captures Spanish Equipment/Status screen + quest HUD showing Magnet Spike weapon icon!
- Issue #4A (Attraction + Repulsion duplicate orbs): marker survives >6.5s stationary, executes Attraction (act 58)
  and Repulsion (act 66), confirms zero ended-by-itself reposts and zero orphaned marker uEffs!
- Issue #5 (Gun model): confirms PEL 3415 spawns on shot and cleanly expires in neutral!
"""
import argparse, json, os, re, sys, time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from repro_bugs_live import LiveSession, LIVE_PROXIES_CNT
from repro_dup_orbs import inspect_eff


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--label', required=True)
    ap.add_argument('--payload-dir', required=True)
    ap.add_argument('--lang', default='es')
    ap.add_argument('--official', action='store_true')
    args = ap.parse_args()

    s = LiveSession(
        args.label, Path(args.payload_dir),
        quest=404,
        dummy_distance=(None if args.official else 1800),
        instrumented=(not args.official),
        language=args.lang,
    )
    try:
        s.ready()
        icon_logs = [l for l in s.log().splitlines() if 'ms-icon:' in l]
        forge_logs = [l for l in s.log().splitlines() if 'LbShop_EqMakeMsg' in l or 'CommonMsg' in l]
        print('SPANISH ICON LOGS:', icon_logs, flush=True)
        print('SPANISH MSG LOGS:', forge_logs, flush=True)

        # Open Pause menu -> Page 2/2 (DRIGHT) -> Status / Equipment ("Estado" / "Equipo") in Spanish!
        s.send('PLUS 8')
        time.sleep(0.8)
        s.send('shot spa_menu_pause')
        time.sleep(0.4)
        s.send('DRIGHT 8')
        time.sleep(0.5)
        s.send('shot spa_menu_page2')
        time.sleep(0.4)
        s.send('A 8')
        time.sleep(0.7)
        s.send('shot spa_menu_status')
        time.sleep(0.4)
        s.send('B 8')
        time.sleep(0.4)
        s.send('DDOWN 8')
        time.sleep(0.3)
        s.send('A 8')
        time.sleep(0.7)
        s.send('shot spa_menu_equip')
        time.sleep(0.4)
        s.send('PLUS 8')
        time.sleep(0.6)

        if args.official:
            # On official 0.18.0 runtime (no dummy fixture): fire a marker shot in camp, verify gun despawns cleanly!
            st0 = len(s.log())
            s.send('ZR 100')
            time.sleep(0.4)
            s.send('A 8')
            time.sleep(0.35)
            s.send('shot official_mid_shot')
            time.sleep(2.2)
            s.send('shot official_neutral_no_gun')
            time.sleep(0.5)
            seg = s.log()[st0:]
            gun_h = re.findall(r'msport: mhf effect 3415 x1 at motion \d+ f6 \(action (?:82|84),[^)]+\): ([0-9a-f]+)', seg)
            gun_info = s.inspect_proxy(int(gun_h[0], 16)) if gun_h else {}
            print('OFFICIAL 0.18.0 SPANISH GUN IN NEUTRAL:', json.dumps(gun_info), flush=True)
            checks = {
                'spanish_icon_painted_2_of_2': any('spa\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP' in l and 'painted 2/2 cells' in l for l in icon_logs),
                'gun_posted': bool(gun_h),
                'gun_despawned_in_neutral': bool(gun_h) and not gun_info.get('alive', True),
            }
            s.report['checks'] = checks
            s.report['all_passed'] = all(checks.values())
            print('CHECKS:', json.dumps(checks, indent=2), flush=True)
            assert s.report['all_passed'], checks
            return

        # Walk deep into Area 1 where Volvidon dummy stands at 1800 cm (Attraction range 1400..4000!)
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

        # Shoot marker at 1800 cm!
        st0 = len(s.log())
        s.send('ZR 120')
        time.sleep(0.4)
        s.send('A 8')
        time.sleep(2.5)
        seg = s.log()[st0:]
        gun_h = re.findall(r'msport: mhf effect 3415 x1 at motion \d+ f6 \(action (?:82|84),[^)]+\): ([0-9a-f]+)', seg)
        gun_info = s.inspect_proxy(int(gun_h[0], 16)) if gun_h else {}
        m_mk = re.findall(r'msport: mhf carrier 32 \(1 rows, PEL 3480\) at [^:]+: ([0-9a-f]+)', seg)
        m1_proxy = int(m_mk[0], 16) if m_mk else 0
        p1 = s.inspect_proxy(m1_proxy) if m1_proxy else {}
        m1_eff = int(p1['effs'][0]['eff'], 16) if p1.get('effs') else 0
        print('SPANISH GUN IN NEUTRAL:', json.dumps(gun_info), flush=True)
        print('t=2.5s MARKER #1:', json.dumps(p1), flush=True)

        # Wait 4.5s stationary -> total 7.0s (> 5s timeout!)
        time.sleep(4.5)
        p1_7s = s.inspect_proxy(m1_proxy) if m1_proxy else {}
        print('t=7.0s MARKER #1 (PAST 5s):', json.dumps(p1_7s), flush=True)

        # Execute ATTRACTION (ZR + X -> act 58, since marker is ~1600-1800 cm > 1400!)
        st_att = len(s.log())
        s.send('ZR 80')
        time.sleep(0.35)
        s.send('X 10')
        time.sleep(3.5)
        seg_att = s.log()[st_att:]
        att_acts = re.findall(r'msport: action (\d+)', seg_att)
        print('ATTRACTION ACTIONS:', att_acts, flush=True)
        s.send('L 8')
        time.sleep(0.6)
        s.send('shot spa_after_attract')
        time.sleep(0.5)

        # Now close to Volvidon (< 1400 cm) -> execute REPULSION (ZR + B -> act 66)!
        st_rep = len(s.log())
        s.send('ZR 80')
        time.sleep(0.35)
        s.send('B 10')
        time.sleep(3.0)
        seg_rep = s.log()[st_rep:]
        rep_acts = re.findall(r'msport: action (\d+)', seg_rep)
        print('REPULSION ACTIONS:', rep_acts, flush=True)
        s.send('L 8')
        time.sleep(0.6)
        s.send('shot spa_after_repel')
        time.sleep(0.5)
        s.send('RSTICK_RIGHT 40')
        time.sleep(0.8)
        s.send('shot spa_pan_right')
        time.sleep(0.5)

        e1_final = inspect_eff(s, m1_eff) if m1_eff else {}
        live_cnt = s.u32(LIVE_PROXIES_CNT)
        full_log = s.log()
        ended_self = [l for l in full_log.splitlines() if 'ended by itself' in l]
        print('FINAL m1_eff (MUST BE DEAD AFTER MOVE):', json.dumps(e1_final), flush=True)
        print('TOTAL LIVE PROXIES:', live_cnt, flush=True)

        checks = {
            'spanish_icon_painted_2_of_2': any('spa\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP' in l and 'painted 2/2 cells' in l for l in icon_logs),
            'gun_despawned_in_neutral': bool(gun_h) and not gun_info.get('alive', True),
            'marker_hit': bool(m1_proxy),
            'marker_survived_past_5s': bool(p1_7s.get('alive')) and p1_7s.get('proxy_state') == 1,
            'attraction_executed': any(a in ('58', '61', '62', '68', '71', '72') for a in att_acts),
            'repulsion_executed': any(a in ('66', '67') for a in rep_acts),
            'zero_ended_by_itself': len(ended_self) == 0,
            'old_marker_ueff_cleaned_up': not e1_final.get('alive', True),
        }
        s.report['checks'] = checks
        s.report['all_passed'] = all(checks.values())
        print('CHECKS:', json.dumps(checks, indent=2), flush=True)
        assert s.report['all_passed'], checks
    finally:
        s.close()


if __name__ == '__main__':
    main()
