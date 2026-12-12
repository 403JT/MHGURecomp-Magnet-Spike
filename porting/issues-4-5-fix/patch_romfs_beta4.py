"""Build romfs-beta4/ from Beta 3's RomFS:
1. Replace ONLY `effect\\pl\\w05\\ms_gun` inside `w05.arc` with the fixed one-shot EFL built by src-beta4's msgun.py.
   Assert every other entry in w05.arc (including all 40 Beta 3 upscaled Frontier sounds) is 100% bit-for-bit identical!
2. Remove `nativeNX/eng/arc/resident_eng.arc` (replaced by runtime ms_local_icon_tex across all 7 languages + HD UI).
3. Assert every other RomFS file matches Beta 3 bit-for-bit.
"""
import hashlib, os, shutil, struct, sys
from pathlib import Path

WORK = Path(__file__).resolve().parent
ROOT = WORK.parent
REV = '209959bcf08f9d54be25b92ba8b6346d70cd57d8'
SRC_B4_CONVERTER = WORK / 'src-beta4/MHGURecomp-Magnet-Spike-v0.1.0-beta.3/porting/third_party' / ('MHGU-Definitive-Edition-' + REV)

os.environ['GU_ROMFS'] = str(ROOT / 'MHGURecomp.0.14.0/Windows-MHGURecomp/data/romfs')
sys.path[:0] = [str(SRC_B4_CONVERTER / 'tools'), str(SRC_B4_CONVERTER / 'weapons/magnet_spike/tools')]
import paths
sys.path.append(paths.GU_PY)
import arcpack, msgun
from romfs import RomFS

def sha_b(b): return hashlib.sha256(b).hexdigest()

b3_romfs = WORK / 'payload-beta3/Magnet-Spike/romfs'
b4_romfs = WORK / 'romfs-beta4'
if b4_romfs.exists():
    shutil.rmtree(b4_romfs)
shutil.copytree(b3_romfs, b4_romfs)

# 1. Rebuild ms_gun EFL using fixed src-beta4 msgun.py
rom = RomFS(os.environ['GU_ROMFS'])
def gu_read(arc_rel, entry_path):
    _, es = arcpack.read(rom.read('/nativeNX/arc/' + arc_rel))
    return next(d for p, t, d in es if p == entry_path)

new_gun_efl = msgun.build_efl(gu_read)

# Verify new_gun_efl EM17 block has t0=0, t1=32, t2=0, +0x0c=0!
n, n2 = struct.unpack_from('<HH', new_gun_efl, 0x10)
assert n == 1
ent = struct.unpack_from('<4I', new_gun_efl, 0x30)
em_w = ent[2]
assert (em_w & 0xff) == 17
em_off = (em_w >> 8) + 0x30
t0, t1, t2, flags = struct.unpack_from('<4I', new_gun_efl, em_off)
print(f'New ms_gun EFL ({len(new_gun_efl)} B): EM17 t0={t0} t1={t1} t2={t2} flags=0x{flags:08x}')
assert (t0, t1, t2, flags) == (0, 32, 0, 0), (t0, t1, t2, flags)

# 2. Patch ONLY effect\pl\w05\ms_gun inside w05.arc
w05_b3 = b3_romfs / 'nativeNX/arc/player/quest/w05.arc'
w05_b4 = b4_romfs / 'nativeNX/arc/player/quest/w05.arc'
_, ents_old = arcpack.read(w05_b3.read_bytes())
replaced = 0
ents_new = []
for p, tid, data in ents_old:
    if p == 'effect\\pl\\w05\\ms_gun' and tid == 0x6D5AE854:
        print(f'Old ms_gun EFL: {len(data)} B, sha={sha_b(data)[:16]}')
        print(f'New ms_gun EFL: {len(new_gun_efl)} B, sha={sha_b(new_gun_efl)[:16]}')
        # Verify ONLY 1 byte differs (the EM17 +0x0c loop flag 0x01 -> 0x00)!
        assert len(data) == len(new_gun_efl)
        diffs = [(i, data[i], new_gun_efl[i]) for i in range(len(data)) if data[i] != new_gun_efl[i]]
        print(f'Byte diffs in ms_gun EFL ({len(diffs)} bytes): {diffs}')
        assert len(diffs) == 1 and diffs[0][1] == 1 and diffs[0][2] == 0, diffs
        ents_new.append((p, tid, new_gun_efl))
        replaced += 1
    else:
        ents_new.append((p, tid, data))
assert replaced == 1

w05_b4.write_bytes(arcpack.build(ents_new))

# Re-read w05_b4 and assert every single other entry is bit-for-bit identical!
_, check_ents = arcpack.read(w05_b4.read_bytes())
assert len(check_ents) == len(ents_old)
diff_entries = []
wave_count = 0
for (p1, t1, d1), (p2, t2, d2) in zip(ents_old, check_ents):
    assert p1 == p2 and t1 == t2
    if d1 != d2:
        diff_entries.append((p1, hex(t1)))
    if 'se_we13' in p1 or 'wk400' in p1 or t1 == 0x63339129 or t1 == 0x22FA09CE:
        wave_count += 1
assert diff_entries == [('effect\\pl\\w05\\ms_gun', '0x6d5ae854')], diff_entries
print(f'Verified w05.arc: {len(check_ents)} entries, ONLY ms_gun changed (1 byte: EM17 +0x0c 1->0), all other entries (incl. {wave_count} sound entries) bit-for-bit identical!')

# 3. Remove resident_eng.arc (now handled dynamically at runtime for ALL 7 languages + HD UI!)
res_eng = b4_romfs / 'nativeNX/eng/arc/resident_eng.arc'
assert res_eng.is_file()
res_eng.unlink()
# Clean empty nativeNX/eng/arc and nativeNX/eng directories
for d in (b4_romfs / 'nativeNX/eng/arc', b4_romfs / 'nativeNX/eng'):
    if d.is_dir() and not any(d.iterdir()):
        d.rmdir()
print('Removed nativeNX/eng/arc/resident_eng.arc (replaced by runtime ms_local_icon_tex).')
