# Weapon audio restoration & upscaling (v0.1.0-beta.3)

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
