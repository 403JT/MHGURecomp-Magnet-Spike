"""Isolated Beta 4 build workspace creator. All writes stay strictly inside antigravity-beta4."""
import argparse, hashlib, json, os, shutil, subprocess, sys
from pathlib import Path

sys.dont_write_bytecode = True
WORK = Path(__file__).resolve().parent
ROOT = WORK.parent
SHARED = ROOT / 'porting'
MERGE = ROOT / 'claude-stall-fix' / 'merge'
REV = '209959bcf08f9d54be25b92ba8b6346d70cd57d8'
TREE = Path('third_party') / ('MHGU-Definitive-Edition-' + REV)

SRC_B3 = WORK / 'src-beta3/MHGURecomp-Magnet-Spike-v0.1.0-beta.3/porting'
SRC_B4 = WORK / 'src-beta4/MHGURecomp-Magnet-Spike-v0.1.0-beta.3/porting'
PAY_B3 = WORK / 'payload-beta3/Magnet-Spike'


def writable(path):
    path = Path(path).absolute()
    if not path.is_relative_to(WORK) or not path.resolve().is_relative_to(WORK):
        raise ValueError(f'Write outside WORK refused: {path}')
    return path


def junction(link, target):
    link, target = writable(link), Path(target).resolve()
    if not target.is_dir():
        raise FileNotFoundError(target)
    link.parent.mkdir(parents=True, exist_ok=True)
    r = subprocess.run(['cmd', '/c', 'mklink', '/J', str(link), str(target)], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(f'junction failed: {r.stdout} {r.stderr}')


def copy_input(src, dst):
    src, dst = Path(src), writable(dst)
    dst.parent.mkdir(parents=True, exist_ok=True)
    (shutil.copytree if src.is_dir() else shutil.copyfile)(src, dst)


def sha(path):
    with Path(path).open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def make(name, source='beta4', romfs_dir=None):
    if Path(name).name != name or name in ('.', '..'):
        raise ValueError('NAME must be a single directory name')
    ws = writable(WORK / 'ws' / name)
    if ws.exists():
        raise SystemExit(f'Workspace exists: {ws}')
    src = SRC_B3 if source == 'beta3' else SRC_B4
    copy_input(src, ws / 'porting')
    por = ws / 'porting'
    junction(ws / 'MHGURecomp.0.14.0', ROOT / 'MHGURecomp.0.14.0')
    junction(ws / 'MHGURecomp-master', ROOT / 'MHGURecomp-master')
    junction(por / TREE / 'dump', ROOT / 'claude-stall-fix/converter' / ('MHGU-Definitive-Edition-' + REV) / 'dump')
    ms = por / TREE / 'weapons/magnet_spike'
    copy_input(SHARED / TREE / 'weapons/magnet_spike/gen', ms / 'gen')
    romfs_src = Path(romfs_dir) if romfs_dir else (PAY_B3 / 'romfs')
    copy_input(romfs_src, ms / 'romfs')
    copy_input(SHARED / 'work/gu_main', por / 'work/gu_main')
    for rel in ('sound-build.json', 'command-build.json', 'reports/smithy-icon-build.json',
                'reports/smithy-model-catalog.json', 'output/ms_sound_data.inc'):
        copy_input(SHARED / rel, por / rel)
    # Refresh sound-build.json player_arc_sha256 to match the workspace's w05.arc (which has Beta 3 upscaled audio + optional ms_gun fix)
    w05 = ms / 'romfs/nativeNX/arc/player/quest/w05.arc'
    sb = json.loads((por / 'sound-build.json').read_text(encoding='utf-8'))
    sb['player_arc_sha256'] = sha(w05)
    (por / 'sound-build.json').write_text(json.dumps(sb, indent=2) + '\n', encoding='utf-8')
    junction(por / 'release-validation/runtime-0.18.0', SHARED / 'release-validation/runtime-0.18.0')
    copy_input(MERGE / 'ws/base-merged/porting/test-profile/save', por / 'test-profile/save')
    print('Workspace ready:', ws, flush=True)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('name')
    ap.add_argument('--source', choices=('beta3', 'beta4'), default='beta4')
    ap.add_argument('--romfs', default=None)
    args = ap.parse_args()
    make(args.name, args.source, args.romfs)
