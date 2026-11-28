# loxisatu

A saturation and distortion plugin, as a VST3 plugin and a standalone app (Windows x64, v0.1, first milestone).

It adds harmonics to your sound, from gentle warmth up to heavy clipping and folding. This first version is a single band; a multiband crossover and a modulation system are planned.

## Signal path

```
Input -> [filters, if "pre"] -> Drive -> Style (waveshaper, oversampled) -> [filters, if "post"] -> Level -> Mix (dry/wet) -> Output
```

- **Input / Output:** plain gain, -24 to +24 dB (output -24 to +12).
- **Drive:** pushes the signal into the shaper, 0 to 48 dB.
- **Style:** the shape of the distortion curve:
  - **Clean tube:** slightly asymmetric, adds even harmonics; a DC blocker removes the offset it creates.
  - **Tape:** a smooth tanh curve followed by a soft high-frequency roll-off.
  - **Soft clip:** a gentle rounded limit.
  - **Hard clip:** a flat ceiling.
  - **Foldback:** a wavefolder that reflects the signal back instead of clipping it.
- **High-pass / Low-pass:** filters on the processed signal only (the dry part of Mix is never filtered).
  - High-pass 20 Hz to 2 kHz, low-pass 500 Hz to 20 kHz. At the end positions (20 Hz / 20 kHz) a filter is off and costs nothing.
  - Slope: 12 or 24 dB per octave (one or two cascaded stages).
  - **Filter pre:** off = after the distortion (tames fizz); on = before the drive (tightens the bass going into the distortion).
  - Cutoff changes are smoothed, so moving them does not click.
- **Level:** gain after the shaper.
- **Auto gain:** lowers the output as you add drive so you can compare tones at similar loudness. It is a rough estimate (-0.5 dB per dB of drive).
- **Mix:** blends dry and processed signals. The dry path is delayed to match the oversampling latency so they stay in phase.

## Oversampling and aliasing

Distortion creates frequencies above what the sample rate can hold, and they fold back as harsh, inharmonic noise (aliasing). Two measures reduce it:

1. **Oversampling:** Off, 2x, 4x, 8x or 16x, using polyphase IIR half-band filters. The plugin processes at the higher rate and comes back down. The resulting latency is reported to the host.
2. **ADAA** (antiderivative anti-aliasing): every style uses a first-order ADAA stage, which reduces aliasing a second way.

## Interface

A black and neon-purple window: a live transfer-curve display for the chosen style and drive, in/out peak meters (clipping is marked), and rotary knobs for Input, Drive, High-pass, Low-pass, Level, Mix and Output. Style, oversampling, filter slope, Auto gain and Filter pre are in the top row. Double-click a knob to reset it. The window is resizable.

## Parameters

| Parameter | Range | Default |
| --- | --- | --- |
| Input | -24 to 24 dB | 0 |
| Drive | 0 to 48 dB | 12 |
| Style | Clean tube, Tape, Soft clip, Hard clip, Foldback | Clean tube |
| Oversampling | Off, 2x, 4x, 8x, 16x | 4x |
| Auto gain | off, on | on |
| High-pass | 20 to 2000 Hz | 20 (off) |
| Low-pass | 500 to 20000 Hz | 20000 (off) |
| Filter slope | 12, 24 dB/oct | 12 |
| Filter pre | off, on | off |
| Level | -24 to 12 dB | 0 |
| Mix | 0 to 100 % | 100 |
| Output | -24 to 12 dB | 0 |

## Design guidelines

loxisatu follows the shared palette and style in [../docs/UI-GUIDELINES.md](../docs/UI-GUIDELINES.md). Its layout (a top row of dropdowns and a row of knobs) does not yet follow the loxivision layout rules; the guidelines list exactly which rules it meets.

## Status and limits

- First milestone: one band, five styles. Not yet measured with test tools (THD, aliasing, null tests) and not tuned by ear, so treat the sound as a starting point.
- The filters' frequency response has not been measured.
- Planned: multiband crossover, many more styles, tone and dynamics controls, feedback, a modulation system, linear-phase mode, presets, undo and A/B.
- Windows x64 VST3 and standalone only. See [BUILDING.md](../BUILDING.md).

## Source map

| File | Role |
| --- | --- |
| `src/Shapers.h` | The styles, their antiderivatives (ADAA) and the DC blocker |
| `src/PluginProcessor.*` | Parameters, smoothing, filters, oversampling, dry/wet, meters |
| `src/PluginEditor.*` | The interface, transfer-curve display, meters |

## Licence

AGPL-3.0-or-later, copyright (C) 2026 Loxive. See [../LICENSE](../LICENSE).

