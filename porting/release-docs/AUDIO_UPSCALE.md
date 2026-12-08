# Weapon audio restoration and upscaling — v0.1.0-beta.3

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
| DSP-ADPCM SNR (mean / min) | `24.71 dB` / `20.9 dB` | `32.90 dB` / `27.8 dB` | — |
| Worst DSP peak sample error | `35,868` | `3243` | — |
| Waveform corr vs clean Frontier | `0.8856` (min `0.6694`) | `0.9768` (min `0.9326`) | — |
| Median `12-16 kHz` / `16-24 kHz` (`wk400`) | wrap static | `-24.6 dB` / `-34.0 dB` | `-26.2 dB` / `-31.8 dB` |
| Median `12-16 kHz` / `16-24 kHz` (`we13`) | wrap static | `-19.1 dB` / `-28.8 dB` | `-26.2 dB` / `-31.8 dB` |

## Scope & limits

- Only the 40 Frontier Magnet Spike waves inside `001.arc`, `mat_b.arc`, `mat_i.arc`, and `w05.arc` changed.
- Every other entry inside those archives (native GU `_g*` fallback waves, `SBKR` banks, `SRQR` request gain
  tables, motions, effects, hitboxes) and all 69 other files in the release ZIP are byte-identical to beta.2.
- Live in-game playback and full-hunt listening remain for player verification; all format, bank, codec, and
  post-ADPCM WAV audition checks passed offline.
