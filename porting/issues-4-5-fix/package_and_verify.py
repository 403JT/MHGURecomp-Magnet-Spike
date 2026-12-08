"""Patch Beta 2 sound ARCs with the upscaled 48 kHz Magnet Spike waves,
package an isolated installable mod folder + ZIP inside antigravity-sound-upscale/,
and run a comprehensive structural, codec, and hash-scope verification suite.
"""
import ctypes
import hashlib
import json
import math
import pathlib
import shutil
import struct
import sys
import zipfile
import numpy as np
import soundfile as sf

ROOT = pathlib.Path(__file__).resolve().parents[2]
WORK = ROOT / 'antigravity-sound-upscale'
BETA2_DIR = WORK / 'beta2_extracted' / 'Magnet-Spike'
OUT_MOD = WORK / 'Magnet-Spike-v0.1.0-beta.2-upscaled-audio' / 'Magnet-Spike'
OUT_ZIP = WORK / 'Magnet-Spike-v0.1.0-beta.2-upscaled-audio.zip'
BLOBS = WORK / 'gu_waves_upscaled'

CONVERTER = ROOT / r'porting\third_party\MHGU-Definitive-Edition-209959bcf08f9d54be25b92ba8b6346d70cd57d8'
sys.path[:0] = [str(CONVERTER / 'tools')]
import paths
sys.path.append(paths.GU_PY)
import arcpack
import snd4u2gu as snd


def sha256_file(p: pathlib.Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def parse_gu_wave_any(d: bytes):
    v, flags, n, secs = struct.unpack_from('<I4sIf', d, 0)
    assert v == 2, v
    samples, rate = struct.unpack_from('<II', d, 0x60)
    return dict(samples=samples, rate=rate, secs=secs,
                coefs=struct.unpack_from('<16h', d, 0x18),
                data=d[0x78:0x78 + n], flags=flags)


def run_synthetic_codec_tests():
    """Port of porting/test_audio_codec.py for ms_dsp_hq.dll."""
    lib = ctypes.CDLL(str(WORK / 'ms_dsp_hq.dll'))
    encode = lib.ms_dsp_encode_hq
    encode.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p]
    encode.restype = ctypes.c_int

    results = {}
    for n in (1, 2, 13, 14, 15, 27, 28, 29, 4800):
        for name, pcm in [
            ('silence', np.zeros(n, dtype=np.int16)),
            ('dc', np.full(n, 12000, dtype=np.int16)),
            ('alternating', np.resize(np.array([-16000, 16000], dtype=np.int16), n)),
        ]:
            pcm = np.ascontiguousarray(pcm, dtype='<i2')
            coefs = np.zeros(16, dtype='<i2')
            packed = np.zeros(((n + 13) // 14) * 8, dtype=np.uint8)
            assert encode(pcm.ctypes.data, n, coefs.ctypes.data, packed.ctypes.data) == 0
            data = packed.tobytes()[:snd.dsp_data_bytes(n)]
            wave = snd.gu_wave(dict(samples=n, rate=48000, coefs=coefs.tolist(), data=data, flags=b'\x01\0\0\x01'))
            parsed = snd.gu_wave_parse(wave)
            back = np.asarray(snd.dsp_decode(parsed['data'], parsed['coefs'], parsed['samples']), dtype=np.float64)
            assert len(back) == n
            src = pcm.astype(np.float64)
            e_s = float(np.sum(src * src))
            e_e = float(np.sum((src - back) ** 2))
            snr = 10 * math.log10(e_s / e_e) if e_s and e_e else None
            if snr is not None:
                assert snr >= 20.0, f'{name}_{n}: snr={snr}'
            results[f'{name}_{n}'] = dict(samples=n, snr_db=round(snr, 2) if snr is not None else None)

    t = np.arange(48000) / 48000.0
    for name, pcm in [
        ('sine', (16000 * np.sin(2 * np.pi * 440 * t)).astype(np.int16)),
        ('noise', np.random.default_rng(123).integers(-16000, 16000, 48000, dtype=np.int16)),
    ]:
        pcm = np.ascontiguousarray(pcm, dtype='<i2')
        coefs = np.zeros(16, dtype='<i2')
        packed = np.zeros(((len(pcm) + 13) // 14) * 8, dtype=np.uint8)
        assert encode(pcm.ctypes.data, len(pcm), coefs.ctypes.data, packed.ctypes.data) == 0
        data = packed.tobytes()[:snd.dsp_data_bytes(len(pcm))]
        back = np.asarray(snd.dsp_decode(data, coefs.tolist(), len(pcm)), dtype=np.float64)
        src = pcm.astype(np.float64)
        snr = 10 * math.log10(float(np.sum(src * src)) / float(np.sum((src - back) ** 2)))
        assert snr >= 20.0, f'{name}: snr={snr}'
        results[name] = dict(samples=len(pcm), snr_db=round(snr, 2))
    return results


def main():
    # 1. Load all 40 upscaled GU wave blobs
    wave_blobs = {}
    for p in sorted(BLOBS.glob('*.wave')):
        short = p.stem  # e.g. snd_ms_wk400_w01 or snd_ms_we13_w22
        gu_path = f'sound\\se\\pl\\wp\\ms\\{short}'
        wave_blobs[gu_path] = p.read_bytes()
    assert len(wave_blobs) == 40, f'Expected 40 waves, got {len(wave_blobs)}'

    # 2. Fresh copy of Beta 2 mod folder into our isolated output
    if OUT_MOD.parent.exists():
        shutil.rmtree(OUT_MOD.parent)
    shutil.copytree(BETA2_DIR, OUT_MOD)

    # 3. Patch the 4 sound ARCs (ONLY the 40 Frontier Magnet Spike waves!)
    sound_arcs = [
        'romfs/nativeNX/arc/weapon/w05/snd/001.arc',
        'romfs/nativeNX/arc/weapon/w05/snd/mat_b.arc',
        'romfs/nativeNX/arc/weapon/w05/snd/mat_i.arc',
        'romfs/nativeNX/arc/player/quest/w05.arc',
    ]
    expected_replaced = {
        'romfs/nativeNX/arc/weapon/w05/snd/001.arc': 9,
        'romfs/nativeNX/arc/weapon/w05/snd/mat_b.arc': 31,
        'romfs/nativeNX/arc/weapon/w05/snd/mat_i.arc': 31,
        'romfs/nativeNX/arc/player/quest/w05.arc': 40,
    }

    arc_reports = {}
    for rel in sound_arcs:
        orig_bytes = (BETA2_DIR / rel).read_bytes()
        _, orig_es = arcpack.read(orig_bytes)
        new_es = []
        replaced = 0
        untouched = 0
        for ep, et, ed in orig_es:
            if et == snd.TG['WAVE'] and ep in wave_blobs:
                old_w = parse_gu_wave_any(ed)
                new_d = wave_blobs[ep]
                new_w = snd.gu_wave_parse(new_d)
                # Strict invariants: exact sample count, exact 48 kHz rate, 256-byte padded
                assert new_w['samples'] == old_w['samples'], (ep, new_w['samples'], old_w['samples'])
                assert new_w['rate'] == old_w['rate'] == 48000, (ep, new_w['rate'], old_w['rate'])
                assert len(new_d) == len(ed), (ep, len(new_d), len(ed))
                assert (len(new_d) - 0x78) % 0x100 == 0
                new_es.append((ep, et, new_d))
                replaced += 1
            else:
                new_es.append((ep, et, ed))
                untouched += 1
        assert replaced == expected_replaced[rel], (rel, replaced, expected_replaced[rel])
        rebuilt = arcpack.build(new_es)
        (OUT_MOD / rel).write_bytes(rebuilt)
        arc_reports[rel] = dict(
            entries=len(new_es), replaced_waves=replaced, untouched_entries=untouched,
            uncompressed_bytes=sum(len(d) for _, _, d in new_es),
            compressed_bytes=len(rebuilt),
            sha256=sha256_file(OUT_MOD / rel),
        )

    # 4. Full verification suite
    checks = {}

    # 4a. Synthetic DSP-ADPCM boundary tests
    syn = run_synthetic_codec_tests()
    checks['synthetic_codec_tests_29_passed'] = len(syn) == 29

    # 4b. Re-parse every patched ARC and check cross-ARC consistency
    parsed_arcs = {}
    for rel in sound_arcs:
        _, es = arcpack.read((OUT_MOD / rel).read_bytes())
        parsed_arcs[rel] = es
        # Verify every bank references existing waves in the same arc
        wave_names = {p for p, t, _ in es if t == snd.TG['WAVE']}
        for p, t, d in es:
            if t == snd.TG['BANK']:
                b = snd.bank_parse(d)
                assert all(q in wave_names and tt == snd.TG['WAVE'] for q, tt, _ in b['ents']), (rel, p)
            elif t == snd.TG['REQ']:
                r = snd.reqgu_parse(d)
                stab, end = struct.unpack_from('<II', d, 0x20)
                assert stab == 0x34 + 132 * len(r['ents']) and end == len(d)

    checks['all_4_arcs_reparse_and_bank_refs_valid'] = True
    checks['mat_b_equals_mat_i_byte_identical'] = (
        (OUT_MOD / 'romfs/nativeNX/arc/weapon/w05/snd/mat_b.arc').read_bytes() ==
        (OUT_MOD / 'romfs/nativeNX/arc/weapon/w05/snd/mat_i.arc').read_bytes()
    )
    w05_map = {(p, t): d for p, t, d in parsed_arcs['romfs/nativeNX/arc/player/quest/w05.arc']}
    checks['001_entries_identical_in_w05'] = all(
        w05_map.get((p, t)) == d for p, t, d in parsed_arcs['romfs/nativeNX/arc/weapon/w05/snd/001.arc']
    )
    checks['mat_b_entries_identical_in_w05'] = all(
        w05_map.get((p, t)) == d for p, t, d in parsed_arcs['romfs/nativeNX/arc/weapon/w05/snd/mat_b.arc']
    )

    # Check w05.arc sound heap budget (< 20 MB)
    w05_snd_bytes = sum(len(d) for p, t, d in parsed_arcs['romfs/nativeNX/arc/player/quest/w05.arc'] if t in snd.TG.values())
    checks['w05_sound_heap_under_20MB'] = w05_snd_bytes < 20 * 1024 * 1024

    # 4c. Scope check: ALL non-sound files in OUT_MOD must be byte-identical to Beta 2!
    b2_files = sorted(p.relative_to(BETA2_DIR).as_posix() for p in BETA2_DIR.rglob('*') if p.is_file())
    out_files = sorted(p.relative_to(OUT_MOD).as_posix() for p in OUT_MOD.rglob('*') if p.is_file())
    assert b2_files == out_files
    changed = [f for f in b2_files if sha256_file(BETA2_DIR / f) != sha256_file(OUT_MOD / f)]
    checks['only_4_sound_arcs_changed_vs_beta2'] = (sorted(changed) == sorted(sound_arcs))
    checks['all_non_sound_files_byte_identical_to_beta2'] = len(b2_files) - len(changed) == len(b2_files) - 4

    # 4d. Check every non-wave entry in w05.arc (motions, effects, hitboxes, fallback waves, banks, reqs) is byte-identical to Beta 2!
    _, orig_w05 = arcpack.read((BETA2_DIR / 'romfs/nativeNX/arc/player/quest/w05.arc').read_bytes())
    new_w05 = parsed_arcs['romfs/nativeNX/arc/player/quest/w05.arc']
    assert len(orig_w05) == len(new_w05)
    w05_diffs = [ep for (ep, et, ed1), (ep2, et2, ed2) in zip(orig_w05, new_w05) if (ep != ep2 or et != et2 or ed1 != ed2)]
    checks['w05_only_40_frontier_waves_changed'] = (len(w05_diffs) == 40 and set(w05_diffs) == set(wave_blobs.keys()))

    # 4e. Build installable ZIP matching Beta 2 layout (`Magnet-Spike/...`)
    if OUT_ZIP.exists():
        OUT_ZIP.unlink()
    with zipfile.ZipFile(OUT_ZIP, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for f in out_files:
            zf.write(OUT_MOD / f, arcname='Magnet-Spike/' + f)

    # Verify ZIP round-trip integrity
    with zipfile.ZipFile(OUT_ZIP, 'r') as zf:
        assert zf.testzip() is None
        zip_names = sorted(zf.namelist())
        assert zip_names == sorted('Magnet-Spike/' + f for f in out_files)
    checks['zip_integrity_verified'] = True

    # Write SHA256SUMS.txt
    zip_sha = sha256_file(OUT_ZIP)
    (WORK / 'SHA256SUMS.txt').write_text(f'{zip_sha}  {OUT_ZIP.name}\n', encoding='utf-8')

    # Save complete verification report
    verification = dict(
        all_passed=all(checks.values()),
        checks=checks,
        changed_files=changed,
        total_mod_files=len(out_files),
        w05_sound_resource_bytes=w05_snd_bytes,
        arcs=arc_reports,
        zip_file=OUT_ZIP.name,
        zip_bytes=OUT_ZIP.stat().st_size,
        zip_sha256=zip_sha,
        synthetic_codec_summary=dict(
            count=len(syn),
            sine_snr_db=syn['sine']['snr_db'],
            noise_snr_db=syn['noise']['snr_db'],
        ),
    )
    (WORK / 'verification_report.json').write_text(json.dumps(verification, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(verification, indent=2))
    assert verification['all_passed'], 'One or more verification checks failed!'


if __name__ == '__main__':
    main()
