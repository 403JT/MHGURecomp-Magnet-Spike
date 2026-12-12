"""Run build_module.py inside an isolated antigravity-beta4 workspace."""
import json, os, subprocess, sys
from pathlib import Path

sys.dont_write_bytecode = True
WORK = Path(__file__).resolve().parent
ROOT = WORK.parent
name = sys.argv[1]
por = (WORK / 'ws' / name / 'porting').resolve()
if not por.is_relative_to(WORK / 'ws'):
    raise ValueError('Workspace outside WORK')
env = {**os.environ, 'PYTHONDONTWRITEBYTECODE': '1', 'TEMP': str(WORK / 'tmp'), 'TMP': str(WORK / 'tmp')}
(WORK / 'tmp').mkdir(exist_ok=True)
cmd = [str(ROOT / 'porting/.venv/Scripts/python.exe'), '-B', 'build_module.py', '--target', 'recomp']
print('Command:', json.dumps(cmd), '\nCWD:', por, flush=True)
r = subprocess.run(cmd, cwd=por, capture_output=True, text=True, env=env, timeout=900)
(WORK / f'build-{name}.stdout.log').write_text(r.stdout, encoding='utf-8')
(WORK / f'build-{name}.stderr.log').write_text(r.stderr, encoding='utf-8')
print(r.stdout, end='')
print(r.stderr, end='', file=sys.stderr)
print('Build exit:', r.returncode, flush=True)
sys.exit(r.returncode)
