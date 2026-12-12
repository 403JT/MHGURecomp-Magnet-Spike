"""Run all top-level test_*.py scripts in an isolated antigravity-beta4 workspace and compare against base-beta3."""
import json, os, shutil, subprocess, sys, time
from pathlib import Path

sys.dont_write_bytecode = True
WORK = Path(__file__).resolve().parent
ROOT = WORK.parent
PY = ROOT / 'porting/.venv/Scripts/python.exe'
ws = (WORK / 'ws' / sys.argv[1]).resolve()
if not ws.is_relative_to(WORK / 'ws'):
    raise ValueError('Workspace outside WORK')
por = ws / 'porting'

BASELINES = ['backups/before-sprint-roll-1/module/ms_act.c', 'backups/before-draw-chord-1/module',
             'backups/before-feedback-2/module/ms_act.c', 'backups/before-feedback-2/module/ms_class.c',
             'backups/before-feedback-1/module/ms_act.c', 'backups/before-feedback-1/module/ms_class.c',
             'backups/before-recovery-1/ms_act.c', 'backups/before-sharpness-1/baseline.json',
             'backups/parity1-before-world-hits/w05.arc', 'backups/parity2-before-cancel-windows/msbuild.py',
             'reports/baseline-ms_act.c', 'tests/hitstats_fixture.inc', 'tests/sound_fixture.inc']
for rel in BASELINES:
    src, dst = ROOT / 'porting' / rel, por / rel
    if not dst.exists():
        dst.parent.mkdir(parents=True, exist_ok=True)
        (shutil.copytree if src.is_dir() else shutil.copyfile)(src, dst)
if not (ws / 'MHFZZ').exists():
    from make_ws_beta4 import junction
    junction(ws / 'MHFZZ', ROOT / 'MHFZZ')
a3 = por / 'public-release/v0.1.0-alpha.3/repo/porting/module/smithy.c'
if not a3.exists():
    a3.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(ROOT / 'claude-stall-fix/merge/src/alpha3/porting/module/smithy.c', a3)

tmp = WORK / 'tmp'
tmp.mkdir(exist_ok=True)
env = {**os.environ, 'PYTHONDONTWRITEBYTECODE': '1', 'TEMP': str(tmp), 'TMP': str(tmp)}
tests = sys.argv[2:] or sorted(p.name for p in por.glob('test_*.py'))
tag = ws.name
logdir = WORK / ('test-logs-' + tag)
logdir.mkdir(exist_ok=True)
output = WORK / f'test-results-{tag}.json'
results = {}
for test in tests:
    t0 = time.time()
    try:
        r = subprocess.run([str(PY), '-B', test], cwd=por, capture_output=True, text=True, env=env, timeout=900)
        code, stdout, stderr = r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired as exc:
        code = 124
        stdout = (exc.stdout or b'').decode(errors='replace') if isinstance(exc.stdout, bytes) else exc.stdout or ''
        stderr = ((exc.stderr or b'').decode(errors='replace') if isinstance(exc.stderr, bytes) else exc.stderr or '') + '\nTimed out.'
    (logdir / (test + '.stdout.log')).write_text(stdout, encoding='utf-8')
    (logdir / (test + '.stderr.log')).write_text(stderr, encoding='utf-8')
    tail = (stdout.strip().splitlines() or [''])[-1][:400]
    results[test] = {'returncode': code, 'seconds': round(time.time() - t0),
                     'last_stdout_line': tail, 'stderr_tail': stderr.strip().splitlines()[-3:] if code else []}
    output.write_text(json.dumps(results, indent=2) + '\n', encoding='utf-8')
    print(('PASS ' if code == 0 else 'FAIL ') + test + f' ({results[test]["seconds"]} s) ' + tail[:180], flush=True)

ref = WORK / 'test-results-base-beta3.json'
if tag != 'base-beta3' and ref.exists():
    old = json.loads(ref.read_text(encoding='utf-8'))
    common = sorted(old.keys() & results.keys())
    comp = {
        'old_total': len(old), 'old_passed': sum(v['returncode'] == 0 for v in old.values()),
        'new_total': len(results), 'new_passed': sum(v['returncode'] == 0 for v in results.values()),
        'common_count': len(common),
        'pass_fail_differences': {t: {'old': old[t]['returncode'], 'new': results[t]['returncode']}
                                  for t in common if (old[t]['returncode'] == 0) != (results[t]['returncode'] == 0)},
        'new_scripts': {t: results[t]['returncode'] for t in sorted(results.keys() - old.keys())},
        'missing_scripts': sorted(old.keys() - results.keys()),
    }
    (WORK / f'test-comparison-{tag}-vs-beta3.json').write_text(json.dumps(comp, indent=2) + '\n', encoding='utf-8')
    print('\nCOMPARISON VS BETA 3:', json.dumps(comp, indent=2), flush=True)
