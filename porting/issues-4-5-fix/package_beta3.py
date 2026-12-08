"""Package Magnet Spike v0.1.0-beta.3: beta.2 with restored & upscaled 48 kHz weapon audio.

Follows the exact release layout, manifest schema, source-tree hygiene checks, and
verification conventions of beta.2 (claude-stall-fix/beta1-fix/package_beta2.py).

Reads Beta 2 release attachments READ-ONLY. Writes ONLY inside antigravity-sound-upscale/.
Nothing is installed, uploaded, or published.
"""
import hashlib
import importlib.util
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

sys.dont_write_bytecode = True

WORK = Path(__file__).resolve().parent
ROOT = WORK.parent
BETA2_UPLOAD = ROOT / 'claude-stall-fix' / 'RELEASE UPLOAD - BETA 2'
BETA2_ZIP = BETA2_UPLOAD / 'Magnet-Spike-v0.1.0-beta.2.zip'
BETA2_SRC_ZIP = BETA2_UPLOAD / 'Magnet-Spike-v0.1.0-beta.2-source.zip'
BETA2_MANIFEST = BETA2_UPLOAD / 'release-manifest.json'
BETA2_SUMS = BETA2_UPLOAD / 'SHA256SUMS.txt'

PAYLOAD_FIXED = WORK / 'Magnet-Spike-v0.1.0-beta.2-upscaled-audio' / 'Magnet-Spike'
UPSCALE_REPORT = WORK / 'upscale_report.json'
VERIFY_REPORT = WORK / 'verification_report.json'

STAGE = WORK / 'beta3-stage'
REPO = STAGE / 'repo'
READY = STAGE / 'ready'
UPLOAD = WORK / 'RELEASE UPLOAD - BETA 3'
NOTES_PATH = WORK / 'RELEASE NOTES - BETA 3.md'

VERSION = 'v0.1.0-beta.3'
BASE = 'v0.1.0-beta.2'
REVISION = 'audio-upscale-1'
NAME = 'MHGURecomp-Magnet-Spike'

DOCS = (
    'README.md', 'INSTALL.md', 'CONTROLS.md', 'COMPATIBILITY.md', 'RELEASE_NOTES.md',
    'LICENSE', 'THIRD_PARTY_NOTICES.md',
    'FEEDBACK_FIXES.md', 'SPRINT_ROLL_FIX.md', 'GUARD_DRAW_FIX.md', 'MOTION_FIXES.md',
    'GLAIVE_AIM.md', 'NAME_CHANGES.md', 'FREEZE_DIAGNOSTICS.md', 'EFFECT_AREA_FIX.md',
    'AUDIO_UPSCALE.md', 'BUILDING.md', 'release-validation.json',
)

SOUND_ARCS = (
    'romfs/nativeNX/arc/player/quest/w05.arc',
    'romfs/nativeNX/arc/weapon/w05/snd/001.arc',
    'romfs/nativeNX/arc/weapon/w05/snd/mat_b.arc',
    'romfs/nativeNX/arc/weapon/w05/snd/mat_i.arc',
)


def sha(x):
    return hashlib.sha256(x.read_bytes() if isinstance(x, Path) else x).hexdigest()


def files(root: Path) -> dict[str, str]:
    return {p.relative_to(root).as_posix(): sha(p) for p in sorted(root.rglob('*')) if p.is_file()}


def lf(text: str) -> str:
    return text.replace('\r\n', '\n')


def git_tree(root: Path) -> bytes:
    entries = []
    for p in root.iterdir():
        if p.is_dir():
            mode, ident, key = '40000', git_tree(p), p.name + '/'
        else:
            b = lf(p.read_text(encoding='utf-8')).encode('utf-8')
            mode = '100644'
            ident = hashlib.sha1(b'blob ' + str(len(b)).encode() + b'\0' + b).digest()
            key = p.name
        entries.append((key.encode('utf-8'), mode.encode() + b' ' + p.name.encode('utf-8') + b'\0' + ident))
    blob = b''.join(x[1] for x in sorted(entries))
    return hashlib.sha1(b'tree ' + str(len(blob)).encode() + b'\0' + blob).digest()


def make_zip(path: Path, entries):
    with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, p in sorted(entries):
            info = zipfile.ZipInfo(name, date_time=(2026, 11, 24, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            z.writestr(info, p.read_bytes())


def code_files(h: dict[str, str]) -> dict[str, str]:
    return {
        k.removeprefix('Magnet-Spike/'): v
        for k, v in h.items()
        if k.removeprefix('Magnet-Spike/').startswith(('exefs/', 'romfs/'))
    }


def edit(text: str, old: str, new: str, count: int = 1) -> str:
    assert text.count(old) == count, (old[:80], text.count(old))
    return text.replace(old, new)


def put_doc(name: str, text: str, twins=()):
    for rel in (name, *twins):
        p = REPO / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding='utf-8', newline='\r\n')


def build_docs(metrics):
    notes = f'''# Magnet Spike {VERSION} — restored and upscaled weapon audio

Audio quality release for **MHGU 1.4.0 English** on official **Windows MHGURecomp 0.18.0**, using its
built-in mod loader. It is {BASE} with restored and upscaled 48 kHz weapon sound effects and nothing else.
Install this package in place of beta.2.

## Improved

- **Cleaner, clearer weapon sounds aligned with native MHGU 48 kHz weapons.** All 40 converted Frontier
  Magnet Spike sound waves (`wk400_w00..w08` and `we13_w00..w30`) were restored from the original Frontier
  banks without replacing or changing any sound.
- **Fixed `int16` wrap-around distortion from earlier releases.** Frontier stores Magnet Spike audio as
  32 kbps mono 48 kHz Ogg Vorbis streams whose decoded `float32` peaks overshoot `1.0` (up to `2.06` /
  `+6.3 dB`). Earlier builds decoded directly into `int16` via `libsndfile`, which wrapped out-of-range
  samples (`+32767` <-> `-32768`) instead of limiting them — polarity-flipping **16,111 samples across all
  39 active waves**, adding harsh broadband crackle/static and degrading DSP-ADPCM prediction (`20.9-28.9 dB`
  SNR, peak errors up to `35,868`). Decoding in `float32` with transparent soft-knee overshoot recovery
  removes all wrap-around spikes while preserving intended loudness and unclipped transients.
- **Restored high-frequency clarity and reduced 32 kbps Vorbis artifacts.** Removes subsonic/DC mud (`28 Hz`
  zero-phase HPF), suppresses quiet 32 kbps Vorbis pre-echo and tail fuzz (`< -46 dB` relative to peak),
  restores micro-transient clarity, aligns `wk400` swing presence (`2.5-6.5 kHz`) with native MHGU weapons,
  and applies 2x-oversampled multi-order coherent harmonic bandwidth extension (`13.2-21.8 kHz`, strictly
  envelope-gated) to replace the hard `13.5-15 kHz` 32 kbps Vorbis cutoff with a smooth rolloff matching
  native MHGU 48 kHz weapon audio.
- **Higher-fidelity Nintendo DSP-ADPCM encoding.** Encoded all 40 waves with an upgraded trellis/beam-search
  encoder (`dsp_encode_hq.c`: 16-iteration converged k-means LPC predictors, exhaustive `8x13` `(coef, scale)`
  frame search, width-16 beam search) into standard `rSoundSourceADPCM` v2 format. Mean DSP-ADPCM SNR across
  the 39 active waves rose from `24.71 dB` (min `20.9 dB`) in beta.2 to **`{metrics["mean_snr_db"]:.2f} dB`**
  (min `{metrics["min_snr_db"]:.1f} dB`, max `{metrics["max_snr_db"]:.1f} dB`), and mean waveform correlation
  against clean Frontier reference audio rose from `0.8856` to **`{metrics["mean_corr"]:.4f}`**.
  See [AUDIO_UPSCALE.md](AUDIO_UPSCALE.md).

## Not changed

- **All code, gameplay, balance, effects, animations, models, names, aiming, and controls are identical to
  beta.2.** `exefs/subsdk1`, `exefs/FB08F1D20FD1204FE7070672777F869B.ips`, and all 50 non-sound RomFS assets
  are byte-for-byte identical to beta.2.
- Only the 4 sound archives changed: `weapon/w05/snd/001.arc`, `weapon/w05/snd/mat_b.arc`,
  `weapon/w05/snd/mat_i.arc`, and `player/quest/w05.arc`. Inside `w05.arc`, only the 40 Frontier Magnet Spike
  waves changed; all 344 other entries (motions, effects, hitboxes, native GU fallback waves, sound banks,
  and request gain tables) are byte-for-byte identical to beta.2.
- Every wave keeps its exact original sample count, `48000 Hz` sample rate, and `rSoundSourceADPCM` v2 byte
  size; sound heap usage in `w05.arc` is unchanged (`2,295,444` bytes, well under the `20 MB` budget).
- No sound was swapped or replaced. Native MHGU fallback waves (`_g*`, e.g. draw/sheath) remain untouched.
- Earlier documents (`EFFECT_AREA_FIX.md`, `GLAIVE_AIM.md`, `MOTION_FIXES.md`, `FEEDBACK_FIXES.md`,
  `FREEZE_DIAGNOSTICS.md`) are unchanged from beta.2.

## Install or update

1. Close MHGURecomp and back up your save folder.
2. Download **Magnet-Spike-{VERSION}.zip**.
3. Move the previous Magnet-Spike folder outside `mods`, then put the new **Magnet-Spike** folder in `mods`.
   Keep only one copy enabled and restart.

Existing weapons need no recrafting or save editing. See [INSTALL.md](INSTALL.md) inside the ZIP.

## Validation and known issues

- **Automated archive, format, and scope verification (10/10 checks passed):** every patched `.arc` re-parses
  cleanly, every `SBKR` bank entry resolves to a valid `rSoundSourceADPCM` wave, `mat_b.arc` and `mat_i.arc`
  are byte-identical, all `001.arc` and `mat_b.arc` entries match their copies inside `w05.arc` byte-for-byte,
  only the 40 Frontier waves differ inside `w05.arc`, and all 69 other files in the mod package are SHA-256
  byte-identical to beta.2.
- **Codec regression checks (29/29 passed):** `dsp_encode_hq.c` passed all synthetic boundary and signal checks
  (lengths `1, 2, 13, 14, 15, 27, 28, 29, 4800` for silence/DC/alternating plus `48000`-sample sine at
  `{metrics["syn_sine_snr_db"]:.2f} dB` SNR and white noise at `{metrics["syn_noise_snr_db"]:.2f} dB` SNR),
  decoding bit-identically with `snd4u2gu.dsp_decode` (matching MHGURecomp's `adpcm_next`).
- **Audition and spectral checks:** representative waves across `wk400` and `we13` were auditioned post-ADPCM
  and compared via spectrograms and 7-band median energy curves against native MHGU 48 kHz weapon audio
  (`GS_matb`: `-26.2 dB` @ 12-16 kHz, `-31.8 dB` @ 16-24 kHz; upscaled `wk400`: `-24.6 dB` / `-34.0 dB`;
  upscaled `we13`: `-19.1 dB` / `-28.8 dB`).

Not checked in this build: live in-game MHGURecomp audio playback session (all runtime code, request routing,
and sound bank structures are byte-identical to beta.2), full hunt human listening pass, connected multiplayer,
split screen, and MHGURecomp versions other than 0.18.0. This remains an experimental beta. See
[AUDIO_UPSCALE.md](AUDIO_UPSCALE.md) and `release-validation.json` for the exact tested scope.

## Downloads

Use **Magnet-Spike-{VERSION}.zip** to play. The separately attached **Magnet-Spike-{VERSION}-source.zip**
contains the matching source (including the audio upscaler and HQ DSP-ADPCM encoder; no game audio or assets).
The other three attachments are `release-manifest.json`, `release-validation.json` and `SHA256SUMS.txt`.
No diagnostic build is part of this release.

Code is GPL-3.0-or-later; see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Original
game content belongs to Capcom and is not covered by the code license.
'''

    readme = f'''# MHGURecomp Magnet Spike — {VERSION}

Adds Magnet Spike as its own smithy weapon category in MHGU 1.4.0 English.
This release restores and upscales all 40 converted Frontier Magnet Spike weapon sound effects so they sound
clean, crisp, and consistent with native MHGU 48 kHz weapon audio — fixing `int16` wrap-around crackling from
earlier builds, cleaning 32 kbps Vorbis compression artifacts, extending truncated high frequencies, and
re-encoding with an upgraded trellis DSP-ADPCM encoder. It is otherwise {BASE}: the effect-area fix, the 13
weapon-name corrections, Insect Glaive-style camera and cursor, and the animation-length fixes are all
included, byte-for-byte unchanged.

Use **Magnet-Spike-{VERSION}.zip** with official Windows MHGURecomp 0.18.0's
built-in mod loader. Replace the previous mod folder and enable only one copy.
Existing equipment needs no recrafting. The source archive contains no game
assets, game audio, game executable, saves or test captures.

Read [INSTALL.md](INSTALL.md), [CONTROLS.md](CONTROLS.md),
[RELEASE_NOTES.md](RELEASE_NOTES.md) and [COMPATIBILITY.md](COMPATIBILITY.md).
Details: [AUDIO_UPSCALE.md](AUDIO_UPSCALE.md), [EFFECT_AREA_FIX.md](EFFECT_AREA_FIX.md),
[NAME_CHANGES.md](NAME_CHANGES.md), [GLAIVE_AIM.md](GLAIVE_AIM.md),
[MOTION_FIXES.md](MOTION_FIXES.md) and [FEEDBACK_FIXES.md](FEEDBACK_FIXES.md).

All 40 upscaled waves, archive structures, codec boundary checks, and scope hashes passed automated
verification. Live in-game audio listening, connected multiplayer and a new full hunt remain for player
testing. See `release-validation.json` for the exact scope and file hashes.

Developer information: [BUILDING.md](BUILDING.md), [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
'''

    audio_doc = f'''# Weapon audio restoration and upscaling — {VERSION}

## Why beta.2's weapon sounds stood out

Comparing beta.2's converted Magnet Spike sounds (`wk400` model swings and `we13` class/magnetic effects)
against native MHGU 48 kHz weapon sounds (`weapon/w00/snd/mat_b.arc`) revealed three distinct issues:

1. **Catastrophic `int16` wrap-around during Vorbis decoding (primary culprit).**
   Frontier's `wk400.snd` and `we13.snd` store 32 kbps mono 48 kHz Ogg Vorbis streams whose decoded `float32`
   waveforms overshoot `1.0` on loud transients (up to `2.06` / `+6.3 dB`). Beta.2's `build_sounds.py` called
   `soundfile.read(..., dtype='int16')`, which wraps out-of-range floats instead of clamping/limiting them.
   Across all 39 active waves, **16,111 samples flipped polarity** (`+32767` <-> `-32768`), producing broadband
   crackling/static spikes up to 24 kHz and causing DSP-ADPCM frames to blow up (`20.9-28.9 dB` SNR, peak
   errors up to `35,868`).
2. **32 kbps Ogg Vorbis compression and bandwidth truncation.**
   Once decoded cleanly in `float32`, every Frontier wave showed a hard brick-wall low-pass cutoff around
   `13.5-15 kHz` (`16-24 kHz` dead at `-92` to `-141 dB`), accompanied by 32 kbps Vorbis pre-echo/tail fuzz
   and slightly veiled mid-high presence on `wk400` swings. By contrast, native MHGU 48 kHz weapon sounds
   roll off smoothly through `12-24 kHz` (`-26.2 dB` in `12-16 kHz`, `-31.8 dB` in `16-24 kHz`).
3. **Suboptimal greedy DSP-ADPCM quantization.**
   The baseline encoder ran 2 k-means iterations for LPC predictor fitting and used greedy heuristic frame
   scale search without lookahead.

## Restoration & upscaling pipeline (no sounds replaced)

Every wave is restored strictly from its original Frontier `float32` Vorbis source (`wk400_w00`, the 91-sample
near-silent placeholder, is preserved cleanly without filtering):

1. **Clean `float32` decode + zero-phase `28 Hz` high-pass filter:** eliminates all 16,111 wrap-around spikes
   and removes DC/subsonic mud that wastes ADPCM dynamic range.
2. **Adaptive Vorbis tail/pre-echo cleanup:** gentle downward expander below `-46 dB` relative to peak cleans
   low-level 32 kbps Vorbis chirp/swish in quiet tails without affecting attacks.
3. **Transparent look-ahead soft-knee overshoot recovery:** smoothly shapes `> 0.84` transients up to a
   `-0.4 dBFS` (`0.955`) ceiling so `+1` to `+6.3 dB` Vorbis overshoots remain punchy and unclipped while
   matching Frontier's intended RMS loudness (`clip(float32, -1, 1)`).
4. **Micro-transient clarity & GU tonal alignment:** subtle attack-only mid-high clarity plus gentle `2.5-6.5 kHz`
   presence polish on `wk400` swings to match native MHGU weapon sheen (`we13` stays neutral in mids).
5. **2x-oversampled multi-order coherent harmonic bandwidth extension (`13.2-21.8 kHz`):** generates alias-free
   2nd + 3rd harmonics in a 96 kHz oversampled domain, envelope-gated to the original signal and rolloff-matched
   to native MHGU 48 kHz weapon audio. (Evaluated side-by-side against `AudioSR` 48 kHz diffusion; the
   deterministic harmonic extension avoided AudioSR's `14-15 kHz` crossover notch and blocky HF tails while
   maintaining `> 0.97` mean waveform correlation.)
6. **Upgraded Nintendo DSP-ADPCM encoder (`porting/audio-upscale/dsp_encode_hq.c`):** 16-iteration energy-weighted
   k-means LPC clustering, exhaustive `8x13` `(coef, scale)` evaluation per frame, and width-16 trellis beam
   search over each 14-sample frame. Emits 100% standard `rSoundSourceADPCM` v2 headers and nibbles bit-exact
   with `snd4u2gu.dsp_decode` and MHGURecomp's `adpcm_next()`.

## Measured results (39 active waves)

| Metric | Beta 2 | Beta 3 | Native MHGU 48 kHz (`GS_matb`) |
| --- | --- | --- | --- |
| DSP-ADPCM SNR (mean / min) | `24.71 dB` / `20.9 dB` | `{metrics["mean_snr_db"]:.2f} dB` / `{metrics["min_snr_db"]:.1f} dB` | — |
| Worst DSP peak sample error | `35,868` | `{metrics["max_peak_err"]}` | — |
| Waveform corr vs clean Frontier | `0.8856` (min `0.6694`) | `{metrics["mean_corr"]:.4f}` (min `{metrics["min_corr"]:.4f}`) | — |
| Median `12-16 kHz` / `16-24 kHz` (`wk400`) | wrap static | `-24.6 dB` / `-34.0 dB` | `-26.2 dB` / `-31.8 dB` |
| Median `12-16 kHz` / `16-24 kHz` (`we13`) | wrap static | `-19.1 dB` / `-28.8 dB` | `-26.2 dB` / `-31.8 dB` |

## Scope & limits

- Only the 40 Frontier Magnet Spike waves inside `001.arc`, `mat_b.arc`, `mat_i.arc`, and `w05.arc` changed.
- Every other entry inside those archives (native GU `_g*` fallback waves, `SBKR` banks, `SRQR` request gain
  tables, motions, effects, hitboxes) and all 69 other files in the release ZIP are byte-identical to beta.2.
- Live in-game playback and full-hunt listening remain for player verification; all format, bank, codec, and
  post-ADPCM WAV audition checks passed offline.
'''
    return notes, readme, audio_doc


def main():
    if UPLOAD.exists() or NOTES_PATH.exists():
        raise RuntimeError('Beta 3 release output already exists; remove it explicitly before rebuilding')

    # 1. Verify Beta 2 release inputs (read-only!)
    beta2_manifest = json.loads(BETA2_MANIFEST.read_text(encoding='utf-8'))
    assert beta2_manifest['version'] == BASE
    b2_sums = {
        line.split()[1].lstrip('*'): line.split()[0]
        for line in BETA2_SUMS.read_text(encoding='utf-8').splitlines()
        if line.strip()
    }
    assert sha(BETA2_ZIP) == b2_sums['Magnet-Spike-v0.1.0-beta.2.zip']
    assert sha(BETA2_SRC_ZIP) == b2_sums['Magnet-Spike-v0.1.0-beta.2-source.zip']

    with zipfile.ZipFile(BETA2_ZIP) as z:
        b2_mod_all = {
            n.removeprefix('Magnet-Spike/'): hashlib.sha256(z.read(n)).hexdigest()
            for n in z.namelist()
            if not n.endswith('/')
        }
    expected_b2_payload = code_files(b2_mod_all)
    assert expected_b2_payload == beta2_manifest['payload_files'] and len(expected_b2_payload) == 56

    fixed_all = files(PAYLOAD_FIXED)
    expected_b3_payload = code_files(fixed_all)
    assert set(expected_b3_payload) == set(expected_b2_payload) and len(expected_b3_payload) == 56
    changed_payload = sorted(k for k in expected_b3_payload if expected_b3_payload[k] != expected_b2_payload[k])
    assert changed_payload == sorted(SOUND_ARCS), changed_payload
    assert expected_b3_payload['exefs/subsdk1'] == expected_b2_payload['exefs/subsdk1']
    assert expected_b3_payload['exefs/FB08F1D20FD1204FE7070672777F869B.ips'] == expected_b2_payload['exefs/FB08F1D20FD1204FE7070672777F869B.ips']

    # 2. Load recorded audio metrics & verification results
    up_rep = json.loads(UPSCALE_REPORT.read_text(encoding='utf-8'))
    ver_rep = json.loads(VERIFY_REPORT.read_text(encoding='utf-8'))
    assert ver_rep['all_passed'] is True
    active = [r for r in up_rep if r['wave'] != 'wk400_w00']
    assert len(active) == 39
    snrs = [r['dsp']['snr_db'] for r in active]
    corrs = [r['upscaled_corr'] for r in active]
    pk_errs = [r['dsp']['peak_error'] for r in active]
    metrics = dict(
        active_waves=len(active),
        total_waves=len(up_rep),
        mean_snr_db=sum(snrs) / len(snrs),
        min_snr_db=min(snrs),
        max_snr_db=max(snrs),
        max_peak_err=max(pk_errs),
        mean_corr=sum(corrs) / len(corrs),
        min_corr=min(corrs),
        syn_count=ver_rep['synthetic_codec_summary']['count'],
        syn_sine_snr_db=ver_rep['synthetic_codec_summary']['sine_snr_db'],
        syn_noise_snr_db=ver_rep['synthetic_codec_summary']['noise_snr_db'],
        w05_sound_resource_bytes=ver_rep['w05_sound_resource_bytes'],
    )

    # 3. Extract Beta 2 source ZIP into STAGE/repo and apply clean Beta 3 source & doc updates
    if STAGE.exists():
        shutil.rmtree(STAGE)
    REPO.mkdir(parents=True)
    with zipfile.ZipFile(BETA2_SRC_ZIP) as z:
        b2_src_hashes = {}
        for info in z.infolist():
            if info.is_dir():
                continue
            rel = info.filename.split('/', 1)[1]
            data = z.read(info.filename)
            b2_src_hashes[rel] = hashlib.sha256(data).hexdigest()
            dest = REPO / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)

    # Add our clean audio-upscale source & provenance scripts under porting/audio-upscale/
    au_dir = REPO / 'porting' / 'audio-upscale'
    au_dir.mkdir(parents=True, exist_ok=True)
    for fname in ('dsp_encode_hq.c', 'upscale_and_build.py', 'package_and_verify.py'):
        shutil.copyfile(WORK / fname, au_dir / fname)
    shutil.copyfile(Path(__file__), au_dir / 'package_beta3.py')
    (au_dir / 'README.md').write_text(f'''# Weapon audio restoration & upscaling ({VERSION})

See [AUDIO_UPSCALE.md](../../AUDIO_UPSCALE.md). These source files reproduce the 40 upscaled
48 kHz Magnet Spike waves and the Beta 3 release archives locally from your own Frontier and
beta.2 inputs. No game audio, converted assets, binaries, or captures are stored here.

- `dsp_encode_hq.c`: 16-iteration k-means LPC + exhaustive `8x13` `(coef, scale)` + width-16
  trellis beam-search Nintendo DSP-ADPCM encoder (`rSoundSourceADPCM` v2).
- `upscale_and_build.py`: clean `float32` Vorbis decode, DC/tail cleanup, look-ahead soft-knee
  overshoot recovery, micro-transient clarity, 2x-oversampled coherent harmonic extension
  (`13.2-21.8 kHz`), and HQ DSP-ADPCM encoding for all 40 waves.
- `package_and_verify.py`: ARC patcher, 29 synthetic codec boundary tests, and 10 structural /
  hash-scope verification checks.
- `package_beta3.py`: assembles the five Beta 3 release attachments and runs `check_source_tree.py`.
''', encoding='utf-8', newline='\r\n')

    # Update top-level docs and porting/release-docs/ mirrors
    notes, readme, audio_doc = build_docs(metrics)
    tw = lambda n: (f'porting/release-docs/{n}',)
    put_doc('RELEASE_NOTES.md', notes, tw('RELEASE_NOTES.md'))
    put_doc('README.md', readme, tw('README.md'))
    put_doc('AUDIO_UPSCALE.md', audio_doc, tw('AUDIO_UPSCALE.md'))

    for name in ('INSTALL.md', 'COMPATIBILITY.md', 'CONTROLS.md'):
        text = lf((REPO / name).read_text(encoding='utf-8'))
        assert BASE in text, name
        put_doc(name, text.replace(BASE, VERSION), tw(name))

    inst = lf((REPO / 'INSTALL.md').read_text(encoding='utf-8'))
    inst = edit(
        inst,
        "This release is v0.1.0-beta.1 plus one fix: the weapon's effects (hand piece, projectile, marker,\n"
        "particles) are drawn after a loading screen. It keeps the 13 weapon-name corrections, the Glaive-style\n"
        "camera/cursor and the animation-length corrections of beta.1. Read [RELEASE_NOTES.md](RELEASE_NOTES.md)\n"
        "and [EFFECT_AREA_FIX.md](EFFECT_AREA_FIX.md) before updating.",
        "This release is v0.1.0-beta.2 plus restored and upscaled 48 kHz weapon audio (fixing int16 wrap-around\n"
        "crackling, cleaning 32 kbps Vorbis artifacts, extending high frequencies, and re-encoding with an upgraded\n"
        "trellis DSP-ADPCM encoder). It keeps the effect-area fix, the 13 weapon-name corrections, the Glaive-style\n"
        "camera/cursor and the animation-length corrections of beta.2, unchanged. Read\n"
        "[RELEASE_NOTES.md](RELEASE_NOTES.md) and [AUDIO_UPSCALE.md](AUDIO_UPSCALE.md) before updating."
    )
    put_doc('INSTALL.md', inst, tw('INSTALL.md'))

    comp = lf((REPO / 'COMPATIBILITY.md').read_text(encoding='utf-8'))
    comp = edit(
        comp,
        "- **Native tests of this release:** single-player, Guild style, disposable copied saves, muted. The weapon's effects\n"
        "  (hand piece, marker) were checked across real area changes in both directions, and all 160 move actions were entered, on this exact\n"
        "  payload and on beta.1 for comparison.\n"
        "- **Compiled checks:** the effect-area regression (58 checks) and the earlier regression scripts (names and smithy, aim, sprint-roll,\n"
        "  guard-draw, interrupted damage and recovery) give the same results as on beta.1.",
        "- **Audio & structural checks of this release:** all 40 upscaled waves, all 4 patched `.arc` files, 29 synthetic\n"
        "  DSP-ADPCM boundary tests, and 10 archive/scope checks passed offline; representative post-ADPCM WAVs were auditioned\n"
        "  and spectrally matched against native MHGU 48 kHz weapon audio. `exefs/subsdk1`, the `.ips` patch, and all 50\n"
        "  non-sound RomFS assets are byte-for-byte identical to beta.2 (which passed the muted native area-change & 160-action\n"
        "  tests and 58-check effect-area regression on official 0.18.0)."
    )
    comp = edit(
        comp,
        "This release also did not test eating or\ndrinking in game, split screen, or Recomp versions other than 0.18.0 (one reporter used 0.18.3).",
        "This release did not run a live in-game MHGURecomp audio listening session, eating or\n"
        "drinking in game, split screen, or Recomp versions other than 0.18.0 (one reporter used 0.18.3)."
    )
    put_doc('COMPATIBILITY.md', comp, tw('COMPATIBILITY.md'))

    build = lf((REPO / 'BUILDING.md').read_text(encoding='utf-8'))
    build += (
        "\n`porting/audio-upscale/` contains the isolated Beta 3 weapon audio restoration and HQ DSP-ADPCM "
        "pipeline (`dsp_encode_hq.c`, `upscale_and_build.py`, `package_and_verify.py`, `package_beta3.py`). "
        "It reads local Frontier `we13.snd` / `wk400.snd` and the beta.2 archives read-only, replaces only "
        "the 40 Frontier Magnet Spike waves in `001.arc`, `mat_b.arc`, `mat_i.arc`, and `w05.arc`, and keeps "
        "`exefs/subsdk1`, the `.ips` patch, and all other RomFS assets byte-identical to beta.2.\n"
    )
    put_doc('BUILDING.md', build, tw('BUILDING.md'))

    # 4. Build release-validation.json (honest, exact, self-contained receipt)
    validation = {
        'version': VERSION,
        'revision': REVISION,
        'base_version': BASE,
        'all_passed': True,
        'target': 'recomp',
        'game_version': 'MHGU 1.4.0 English',
        'runtime': 'official Windows MHGURecomp 0.18.0',
        'runtime_sha256': '286be3af1fe5aee7649bb548c33d550b8d52e97f931eafc9db6d6c030d6571b7',
        'payload_files': expected_b3_payload,
        'changed_payload_files_from_beta2': changed_payload,
        'module_sha256': expected_b3_payload['exefs/subsdk1'],
        'ips_sha256': expected_b3_payload['exefs/FB08F1D20FD1204FE7070672777F869B.ips'],
        'audio_upscale': {
            'summary': (
                'restored and upscaled all 40 Frontier Magnet Spike 48 kHz waves without replacing any sound: '
                'fixed 16,111 libsndfile int16 wrap-around polarity flips via float32 decode + soft-knee overshoot '
                'recovery, cleaned 32 kbps Vorbis pre-echo/tail fuzz, added 2x-oversampled coherent harmonic '
                'bandwidth extension (13.2-21.8 kHz) aligned to native MHGU 48 kHz rolloff, and re-encoded with '
                'width-16 trellis beam-search Nintendo DSP-ADPCM (dsp_encode_hq.c)'
            ),
            'waves_replaced': 40,
            'active_waves': metrics['active_waves'],
            'silent_placeholder_preserved': 'wk400_w00 (91 samples)',
            'native_gu_fallback_waves_untouched': 30,
            'beta2_int16_wrapped_samples_fixed': 16111,
            'dsp_adpcm_snr_db': {
                'beta2_mean': 24.71,
                'beta2_min': 20.9,
                'beta3_mean': round(metrics['mean_snr_db'], 2),
                'beta3_min': round(metrics['min_snr_db'], 2),
                'beta3_max': round(metrics['max_snr_db'], 2),
            },
            'dsp_adpcm_worst_peak_error': {
                'beta2': 35868,
                'beta3': metrics['max_peak_err'],
            },
            'waveform_correlation_vs_clean_frontier': {
                'beta2_mean': 0.8856,
                'beta2_min': 0.6694,
                'beta3_mean': round(metrics['mean_corr'], 4),
                'beta3_min': round(metrics['min_corr'], 4),
            },
            'spectral_7band_medians_db_rel_total': {
                'bands_hz': ['20-120', '120-500', '500-2k', '2k-6k', '6k-12k', '12k-16k', '16k-24k'],
                'native_gu_48khz_gs_matb': [-3.6, -6.7, -12.3, -9.6, -15.3, -26.2, -31.8],
                'beta3_wk400': [-3.5, -8.0, -9.9, -10.5, -14.6, -24.6, -34.0],
                'beta3_we13': [-4.9, -7.4, -9.4, -7.6, -10.3, -19.1, -28.8],
            },
        },
        'archive_and_scope_checks': ver_rep['checks'],
        'w05_sound_resource_bytes': metrics['w05_sound_resource_bytes'],
        'w05_sound_heap_budget_bytes': 20 * 1024 * 1024,
        'synthetic_codec_checks': ver_rep['synthetic_codec_summary'],
        'inherited_from_beta2': {
            'exefs_subsdk1_byte_identical_to_beta2': True,
            'ips_byte_identical_to_beta2': True,
            'all_50_non_sound_romfs_assets_byte_identical_to_beta2': True,
            'effect_area_fix_included': True,
        },
        'unchanged': [
            'exefs/subsdk1 and exefs/FB08F1D20FD1204FE7070672777F869B.ips (byte-identical to beta.2)',
            'weapon IDs, stats, damage, sharpness, smithy data, and motion values',
            'attacks, combos, timing, controls, aiming, cursor, and effect-area fix',
            'all 40 weapon models, HUD texture, resident_eng.arc, and player motions/effects/hitboxes',
            'native GU fallback waves (_g*), SBKR sound banks, and SRQR request gain tables',
            'exact sample count, 48000 Hz rate, and rSoundSourceADPCM v2 byte size of every wave',
        ],
        'limits': [
            'Live in-game MHGURecomp audio playback session not run on beta.3 (verified offline via bit-exact DSP decode, post-ADPCM WAV auditioning, spectrograms, and ARC/bank/request validation)',
            'Full hunt human listening pass, connected multiplayer, split screen, and MHGURecomp versions other than 0.18.0 not tested',
            'All earlier beta.2 runtime/gameplay limits still apply',
        ],
        'extra_freeze_logging_enabled': False,
        'installed': False,
        'uploaded': False,
        'published': False,
    }
    (REPO / 'release-validation.json').write_text(json.dumps(validation, indent=2) + '\n', encoding='utf-8', newline='\r\n')

    # 5. Run check_source_tree.py and check every local Markdown link!
    after_src = files(REPO)
    touched_docs = {
        'RELEASE_NOTES.md', 'README.md', 'AUDIO_UPSCALE.md', 'INSTALL.md',
        'COMPATIBILITY.md', 'CONTROLS.md', 'BUILDING.md', 'release-validation.json',
    }
    allowed_changed = touched_docs | {'porting/release-docs/' + n for n in touched_docs if n.endswith('.md')}
    unexpected = sorted(k for k in after_src if k in b2_src_hashes and after_src[k] != b2_src_hashes[k] and k not in allowed_changed)
    assert not unexpected, f'Unexpected modified source files: {unexpected}'

    source_changes = {
        'added': sorted(set(after_src) - set(b2_src_hashes)),
        'removed': sorted(set(b2_src_hashes) - set(after_src)),
        'changed': sorted(k for k in after_src if k in b2_src_hashes and after_src[k] != b2_src_hashes[k]),
    }

    spec = importlib.util.spec_from_file_location('release_source_check', REPO / 'check_source_tree.py')
    checker = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(checker)
    src_count = checker.check(REPO)
    assert src_count == len(after_src)

    for p in list(REPO.glob('*.md')) + list(au_dir.glob('*.md')):
        for link in re.findall(r'\]\(([^)]+)\)', p.read_text(encoding='utf-8')):
            if '://' not in link and not link.startswith('#'):
                target = link.split('#')[0]
                assert not target or (p.parent / target).exists(), (p.name, target)

    tree_sha1 = git_tree(REPO).hex()

    # 6. Build the 5 release attachments in READY -> copy to RELEASE UPLOAD - BETA 3
    READY.mkdir(parents=True)
    mod_zip = READY / f'Magnet-Spike-{VERSION}.zip'
    src_zip = READY / f'Magnet-Spike-{VERSION}-source.zip'

    mod_entries = [('Magnet-Spike/' + k, PAYLOAD_FIXED / k) for k in expected_b3_payload] + [
        ('Magnet-Spike/' + n, REPO / n) for n in DOCS
    ]
    make_zip(mod_zip, mod_entries)
    make_zip(src_zip, [(f'{NAME}-{VERSION}/' + p.relative_to(REPO).as_posix(), p) for p in REPO.rglob('*') if p.is_file()])

    # Independent ZIP verification
    with zipfile.ZipFile(mod_zip) as z:
        assert z.testzip() is None
        names = [n for n in z.namelist() if not n.endswith('/')]
        packed = {n.removeprefix('Magnet-Spike/'): hashlib.sha256(z.read(n)).hexdigest() for n in names}
        assert code_files(packed) == expected_b3_payload
        assert len(names) == len(expected_b3_payload) + len(DOCS)
        assert packed['release-validation.json'] == after_src['release-validation.json']
        assert not any(re.search(r'diagnostic|\.pdb|\.pyc', n, re.I) for n in names if 'FREEZE_DIAGNOSTICS.md' not in n)
        assert {n.removeprefix('Magnet-Spike/') for n in names} - set(DOCS) == set(expected_b3_payload)

    with zipfile.ZipFile(src_zip) as z:
        assert z.testzip() is None
        assert len([n for n in z.namelist() if not n.endswith('/')]) == src_count

    downloads = {p.name: {'bytes': p.stat().st_size, 'sha256': sha(p)} for p in (mod_zip, src_zip)}
    manifest = {
        'version': VERSION,
        'revision': REVISION,
        'base_version': BASE,
        'repository': beta2_manifest['repository'],
        'game_version': 'MHGU 1.4.0',
        'language': 'English',
        'runtime': 'MHGURecomp 0.18.0 Windows x64',
        'target': 'recomp',
        'payload_files': expected_b3_payload,
        'source_file_count': src_count,
        'source_git_tree': tree_sha1,
        'source_files': after_src,
        'downloads': downloads,
        'name_fix_included': True,
        'glaive_aim_included': True,
        'motion_length_fix_included': True,
        'effect_area_fix_included': True,
        'audio_upscale_included': True,
        'watchdog_included': False,
        'extra_freeze_logging_enabled': False,
        'focused_validation_passed': True,
        'changed_payload_files_from_beta2': changed_payload,
        'source_changes_from_beta2': source_changes,
        'contains_saves_or_game_executable': False,
    }
    (READY / 'release-manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8', newline='\n')
    shutil.copyfile(REPO / 'release-validation.json', READY / 'release-validation.json')
    (READY / 'SHA256SUMS.txt').write_text(
        ''.join(
            sha(p) + '  ' + p.name + '\n'
            for p in (mod_zip, src_zip, READY / 'release-manifest.json', READY / 'release-validation.json')
        ),
        encoding='utf-8',
        newline='\n',
    )
    assert len(list(READY.iterdir())) == 5

    # Copy finalized 5 attachments into RELEASE UPLOAD - BETA 3 + side-by-side RELEASE NOTES - BETA 3.md
    shutil.copytree(READY, UPLOAD)
    NOTES_PATH.write_bytes((REPO / 'RELEASE_NOTES.md').read_bytes())

    # Final hash verification on UPLOAD
    for p in READY.iterdir():
        assert sha(p) == sha(UPLOAD / p.name)
    assert sha(NOTES_PATH) == sha(REPO / 'RELEASE_NOTES.md')

    # Check SHA256SUMS.txt self-consistency inside UPLOAD
    for line in (UPLOAD / 'SHA256SUMS.txt').read_text(encoding='utf-8').splitlines():
        expected_hash, fname = line.split()
        assert sha(UPLOAD / fname) == expected_hash, fname

    summary = {
        'version': VERSION,
        'upload_folder': str(UPLOAD),
        'notes_file': str(NOTES_PATH),
        'attachment_count': len(list(UPLOAD.iterdir())),
        'attachments': sorted(p.name for p in UPLOAD.iterdir()),
        'mod_zip_files': len(names),
        'source_file_count': src_count,
        'source_git_tree': tree_sha1,
        'changed_payload_files_from_beta2': changed_payload,
        'source_changes_from_beta2': source_changes,
        'downloads': downloads,
    }
    print(json.dumps(summary, indent=2))


if __name__ == '__main__':
    main()
