"""Isolated live MHGURecomp test runner for Beta 4 (Issues #4A, #4B, #5).

All writes stay strictly under antigravity-beta4/runs/. Uses muted runtime and disposable save copies.
"""
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path
import hashlib

sys.dont_write_bytecode = True
WORK = Path(__file__).resolve().parent
ROOT = WORK.parent
PORTING = ROOT / 'porting'
RUNS = WORK / 'runs'

MAIN_BASE = 0x200000
PROXY_VT = MAIN_BASE + 0x1731578
EFF_VT = MAIN_BASE + 0x17317dc
LIVE_PROXIES_CNT = MAIN_BASE + 0x1850a50


def sha(path):
    with Path(path).open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def files_map(root):
    return {p.relative_to(root).as_posix(): sha(p) for p in Path(root).rglob('*') if p.is_file()}


class LiveSession:
    def __init__(self, label, payload_root, quest=404, dummy_distance=1200, instrumented=True, language=None):
        if not re.fullmatch('[a-z0-9_-]+', label):
            raise ValueError('Invalid label')
        self.folder = RUNS / label
        if self.folder.exists():
            raise RuntimeError(f'Session folder already exists: {self.folder}')
        self.source = PORTING / 'test-profile/save/save_0'
        self.source_hashes = {n: sha(self.source / n) for n in ('system', 'system_backup')}
        save = self.folder / 'save/save_0'
        save.mkdir(parents=True)
        for name in self.source_hashes:
            shutil.copyfile(self.source / name, save / name)
        self.payload = files_map(payload_root)
        shutil.copytree(payload_root, self.folder / 'mods/Magnet-Spike')
        cfg = '[Display]\nMode = Windowed\nResolution = 1280x720\n[Application]\nConfirmExit = Off\n[Audio]\nVolume = 0\n'
        config = self.folder / 'mhgurecomp.ini'
        config.write_text(cfg, encoding='utf-8')
        self.control = self.folder / 'control.txt'
        self.control.write_text('fps 60\n', encoding='utf-8')
        exe = (ROOT / 'MHGURecomp-master/build/mhgurecomp.exe' if instrumented else
               PORTING / 'release-validation/runtime-0.18.0/Windows-MHGURecomp/mhgurecomp.exe')
        env = {k: v for k, v in os.environ.items() if not k.startswith('MHGU_')}
        env.update(
            MHGU_HOME=str(self.folder),
            MHGU_SAVE_DIR=str(self.folder / 'save'),
            MHGU_MODS_DIR=str(self.folder / 'mods'),
            MHGU_CONFIG=str(config),
            MHGU_DATA_DIR=str(ROOT / 'MHGURecomp.0.14.0/Windows-MHGURecomp/data'),
            MHGU_HIDDEN='1',
            MHGU_AUDIO_GAIN='0',
            MHGU_PAD_PATH='__beta4_fixture__',
            MHGU_CONTROL=str(self.control),
            MHGU_LOG_MOVES='1',
            MHGU_LDN_SERVER='Off',
            MHGU_QUICKHUNT=str(quest),
        )
        if language:
            env['MHGU_LANG'] = language
        if dummy_distance is not None:
            env.update(MHGU_DUMMY=str(dummy_distance), MHGU_DUMMY_FACE='1')
        self.samples = 0
        self.report = {'label': label, 'instrumented': instrumented, 'quest': quest,
                       'dummy_distance': dummy_distance, 'muted': True}
        with (self.folder / 'console.log').open('wb') as out:
            self.process = subprocess.Popen(
                [str(exe)], cwd=self.folder, env=env,
                stdout=out, stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW
            )

    def log(self):
        p = self.folder / 'log.txt'
        return p.read_text(errors='replace') if p.exists() else ''

    def send(self, text):
        with self.control.open('a', encoding='utf-8') as f:
            f.write(text + '\n')

    def wait(self, pred, timeout=20):
        until = time.monotonic() + timeout
        while self.process.poll() is None and time.monotonic() < until:
            if 'FATAL:' in self.log():
                raise RuntimeError('Native fatal')
            v = pred()
            if v:
                return v
            time.sleep(0.05)
        raise RuntimeError('Wait timed out')

    def ready(self):
        self.wait(lambda: 'msport: hunter stats:' in self.log(), 180)
        self.player = int(re.findall(r'msport: class 5 object ([0-9a-f]+)', self.log())[-1], 16)
        time.sleep(7)
        self.send('X 8')
        self.wait(lambda: 'weapon in hand (joint' in self.log(), 20)
        time.sleep(2)

    def absmem(self, addr, size):
        self.samples += 1
        path = self.folder / f'abs-{self.samples}.bin'
        self.send(f'memsave {addr:x} {size:x} {path.name}')
        self.wait(lambda: path.exists() and path.stat().st_size == size, 10)
        return path.read_bytes()

    def u32(self, addr):
        return struct.unpack('<I', self.absmem(addr, 4))[0]

    def memory(self, offset, size):
        return self.absmem(self.player + offset, size)

    def inspect_proxy(self, h):
        raw = self.absmem(h, 0x1c8)
        vt = struct.unpack_from('<I', raw, 0)[0]
        if vt != PROXY_VT:
            return {'handle': hex(h), 'alive': False, 'vt': hex(vt)}
        st = struct.unpack_from('<I', raw, 0xc)[0] & 7
        p_state = raw[0x30]
        p_step = raw[0x31]
        kids = struct.unpack_from('<I', raw, 0x15c)[0]
        effs = []
        for c in range(min(kids, 2)):
            eh = struct.unpack_from('<I', raw, 0x150 + 4 * c)[0]
            if eh >= 0x08000000 and eh < 0xa8000000 and (eh & 3) == 0:
                eraw = self.absmem(eh, 0x200)
                evt = struct.unpack_from('<I', eraw, 0)[0]
                if evt == EFF_VT:
                    est = struct.unpack_from('<I', eraw, 0xc)[0] & 7
                    pos = struct.unpack_from('<3f', eraw, 0x40)
                    gen = struct.unpack_from('<I', eraw, 0x1f0)[0]
                    # count generators & live particles
                    ng, npart = 0, 0
                    while gen >= 0x08000000 and gen < 0xa8000000 and (gen & 3) == 0 and ng < 32:
                        graw = self.absmem(gen, 0xb8)
                        part = struct.unpack_from('<I', graw, 0xb0)[0]
                        p_cnt = 0
                        while part >= 0x08000000 and part < 0xa8000000 and (part & 3) == 0 and p_cnt < 100:
                            p_cnt += 1
                            part = self.u32(part + 4)
                        npart += p_cnt
                        ng += 1
                        gen = struct.unpack_from('<I', graw, 0xc)[0]
                    effs.append({'eff': hex(eh), 'unit_state': est, 'pos': [round(x, 1) for x in pos],
                                 'gens': ng, 'live_particles': npart})
        return {
            'handle': hex(h), 'alive': True, 'unit_state': st, 'proxy_state': p_state,
            'proxy_step': p_step, 'kids': kids, 'visible': raw[0x18c],
            'area': struct.unpack_from('<I', raw, 0x1a4)[0], 'effs': effs,
        }

    def close(self):
        if self.process.poll() is None:
            self.send('sdlquit')
            try:
                self.process.wait(timeout=25)
            except subprocess.TimeoutExpired:
                self.process.terminate()
                self.process.wait(timeout=10)
        self.report['exit_code'] = self.process.returncode
        self.report['source_saves_unchanged'] = all(sha(self.source / n) == v for n, v in self.source_hashes.items())
        self.report['fatal'] = 'FATAL:' in self.log()
        (self.folder / 'report.json').write_text(json.dumps(self.report, indent=2) + '\n', encoding='utf-8')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--label', required=True)
    ap.add_argument('--payload-dir', required=True)
    args = ap.parse_args()

    s = LiveSession(args.label, Path(args.payload_dir), quest=404, dummy_distance=1200, instrumented=True)
    try:
        s.ready()
        # Walk into area 1 where Volvidon dummy is
        s.send('STICK_UP 600')
        s.wait(lambda: s.memory(0x1054, 1)[0] not in (0, 255), 40)
        s.send('STICK_NEUTRAL 6000\nL 8')
        time.sleep(1.3)
        s.send('RSTICK_UP 10')
        time.sleep(0.7)

        # 1. Shoot marker at monster (ZR + A) -> tests Issue #5 (ms_gun) and places marker
        start = len(s.log())
        s.send('ZR 150')
        time.sleep(0.6)
        s.send('A 8')
        time.sleep(3.5)
        text = s.log()[start:]
        s.send('shot after_marker_shot')
        time.sleep(0.8)

        # Find ms_gun proxy from log ("mhf effect <id> ... (action 82|84, ... mode 0 joint c): <handle>")
        gun_handles = re.findall(r'msport: mhf effect (\d+) x\d+ at motion \d+ f6 \(action (?:82|84),.*?\): ([0-9a-f]+)', text)
        gun_info = [s.inspect_proxy(int(h, 16)) for _, h in gun_handles]
        print('GUN HANDLES AFTER RETURNING TO NEUTRAL (3.5s):', json.dumps(gun_info), flush=True)

        # Find marker carrier handle
        mk_handles = re.findall(r'msport: mhf carrier \d+ \(\d+ rows, PEL 3480\) at [^:]+: ([0-9a-f]+)', text)
        mk_info = [s.inspect_proxy(int(h, 16)) for h in mk_handles]
        print('MARKER AFTER SHOT:', json.dumps(mk_info), flush=True)

        # 2. Do Attraction (ZR + X or ZR + B depending on range) and Repulsion (ZR + B / ZR + Y)!
        # Let's check controls: in ms_act.c:
        # cond 10: d > 1400 && d < 4000 (Attraction: ZR + X / Y? Wait: PAD_U = X/Y, PAD_R = A/B, PAD_D = B/A)
        # Let's trigger BOTH Repulsion (aim + PAD_D = B in Switch layout!) and Attraction (aim + PAD_U = X or PAD_R = A)!
        # Wait: let's log what actions fire for ZR+B, ZR+X, ZR+Y!
        for step_name, btn in [('repulsion_1', 'B'), ('repulsion_2', 'B'), ('attract_1', 'X'), ('attract_2', 'Y')]:
            st0 = len(s.log())
            s.send('ZR 100')
            time.sleep(0.4)
            s.send(f'{btn} 10')
            time.sleep(3.0)
            seg = s.log()[st0:]
            acts = re.findall(r'msport: action (\d+)', seg)
            carriers = re.findall(r'msport: mhf carrier \d+ \(\d+ rows, PEL (\d+)\) at ([^:]+): ([0-9a-f]+)', seg)
            fx_posts = re.findall(r'msport: mhf effect (\d+) x(\d+) at motion \d+ f\d+ \(action (\d+),.*?\): ([0-9a-f]+)', seg)
            s.send(f'shot {step_name}')
            time.sleep(0.6)
            print(f'STEP {step_name} ({btn}): acts={acts} carriers={carriers} fx_posts={fx_posts[:10]}', flush=True)
            # Check live proxies of any newly seen carriers or fx_posts (especially 3417, 3480, 3483)
            for pid_s, _, h_s in carriers:
                print(f'  carrier PEL {pid_s} {h_s}:', json.dumps(s.inspect_proxy(int(h_s, 16))), flush=True)
            for pid_s, _, act_s, h_s in fx_posts:
                if int(pid_s) in (3417, 3480, 3483, 3484, 3485):
                    print(f'  motion_post PEL {pid_s} (act {act_s}) {h_s}:', json.dumps(s.inspect_proxy(int(h_s, 16))), flush=True)

        # Wait 4 more seconds in neutral and re-check gun & marker & repulsion/attraction handles!
        time.sleep(4.0)
        s.send('shot final_neutral')
        time.sleep(0.8)
        all_log = s.log()
        all_special = []
        for m in re.finditer(r'msport: (?:mhf carrier \d+ \(\d+ rows, PEL (\d+)\) at [^:]+|mhf effect (\d+) x\d+ at motion \d+ f\d+ \(action (\d+),[^)]+\)): ([0-9a-f]+)', all_log):
            pid = int(m.group(1) or m.group(2))
            h = int(m.group(4), 16)
            if pid in (3417, 3480, 3483, 3484, 3485) or (m.group(3) in ('82', '84')):
                info = s.inspect_proxy(h)
                all_special.append({'pid': pid, 'handle': hex(h), 'info': info})
        print('\n=== FINAL NEUTRAL CHECK (+4s) ===', flush=True)
        for item in all_special:
            print(' ', json.dumps(item), flush=True)
        s.report['final_special'] = all_special
        s.report['live_proxies_count'] = s.u32(LIVE_PROXIES_CNT)
        print('TOTAL LIVE PROXIES:', s.report['live_proxies_count'], flush=True)
    finally:
        s.close()


if __name__ == '__main__':
    main()
