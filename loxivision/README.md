# loxivision

A spectrogram and true-waveform analyser, as a VST3 plugin and a standalone app (Windows x64, v0.1).

It listens to your track and draws two views on one shared time axis: a **spectrogram** on top (frequency over time) and the **real waveform** below. The audio passes through untouched, so loxivision adds no latency and no sound of its own.

What makes it different: the display is tied to your song's **bar loop**, not to a clock. Everything is stored by its position inside the loop, so you can scroll or zoom to any spot and it stays exactly where it is.

## The interface

The whole window is the viewport. There is no toolbar. See [../docs/UI-GUIDELINES.md](../docs/UI-GUIDELINES.md) for the full design rules.

- **Bottom right**, above the scrollbar, four small icons:
  - **Padlock:** loop lock on (data stays at its place in the bar loop) or off (scrolling history).
  - **Pause bars:** freeze, to stop recording and inspect.
  - **4B:** loop length in bars. Click to cycle 1, 2, 4, 8.
  - **Gear:** opens the settings panel (FFT mode, colour map, loop length, anchor bar, dB range, frequency range, tilt, fallback BPM, own title bar, always on top, Dock/Detach).
- **Three checkboxes**, to the left of the icons. All are off by default, so the viewport stays clean:
  - **Info:** the hover readout (frequency, nearest note and cents, position in the loop as `bar.beat` and milliseconds).
  - **Status:** loop length, tempo and zoom.
  - **Labels:** the frequency scale, bar numbers and the amplitude tag.
- **Top right:** a small logo. **Bottom edge:** a scrollbar that runs the full width of the window.
- **Compact mode:** in a small window (under 480 px wide or 220 px tall) the icons and checkboxes hide, leaving just the viewport and the logo. Hover the bottom strip to bring them back.
- **One window:** the plugin opens as the host's own plugin window and stays until you close it.
- **Own title bar (Windows, optional):** replaces the host window's title bar with a thin bar over the top of the viewport, with the logo, a drag area and a close button. It is on by default and can be switched off in the settings panel, which restores the host's bar. It has only been tested in the Standalone, not inside a DAW.
- **Always on top (Windows, optional):** keeps the window above the host's other windows, and hides it while the host is minimised. On by default; switch it off in the settings panel.
- **Detach (optional):** the Dock/Detach button in the settings panel moves the view into its own floating window.
- **Remembers where you left it:** zoom, scroll position, the splitter, the docked window size and the options are saved with the plugin state and come back when you reopen it or reload the project.
## Controls

| Action | How |
| --- | --- |
| Scroll through the loop | Mouse wheel, drag, or the scrollbar |
| Zoom time | Ctrl + wheel (zooms around the cursor) |
| Zoom waveform height | Alt + wheel over the waveform |
| Reset zoom | Double-click |
| Resize a view | Drag the bar between the spectrogram and the waveform |
| Hide a view | Drag that bar fully up (hides the spectrogram) or fully down (hides the waveform); a thin handle stays so you can drag it back |

## How it works

1. **Audio in, audio out.** The audio thread copies a mono mix of the signal into a lock-free buffer and returns the audio unchanged. It does no allocation, no locking and no I/O.
2. **Analysis thread.** A background thread runs a Blackman-Harris windowed FFT once every 1024 samples and turns each result into 768 log-spaced frequency rows (20 Hz to 20 kHz). Three FFT modes trade time against frequency detail:
   - **Transient** (1024 points): sharp in time, good for drums.
   - **All-round** (4096 points): the default balance.
   - **Harmonic** (16384 points): sharp in frequency, good for bass and tonal material.
3. **True waveform.** Alongside each spectrogram column the thread records the minimum and maximum sample of every 32-sample slice, so the waveform keeps real detail when you zoom in.
4. **Drawing.** The interface reads new columns, maps them through a colour map (Cyber, Viridis, Magma, Inferno, Plasma, Grayscale, Ice) with an adjustable dB floor and ceiling, frequency range and tilt, and repaints only when something changed.

### Loop-locked display

- The loop is 1, 2, 4 or 8 bars long (1 by default) and starts on the bar you choose with **Anchor**.
- With a host (for example Ableton Live), the playhead follows the host's own position in the song, including when the host is stopped. Each new pass writes into the same slots and only overwrites what it redraws. Nothing slides.
- While the host is stopped, or Freeze is on, nothing is overwritten.
- With no host tempo (standalone) it free-runs at the **BPM** slider's tempo.
- Changing the loop length, tempo or anchor clears the loop, because the old data would no longer line up.
- Columns trail the host clock slightly; the code compensates by one column (about 21 ms at 48 kHz). That figure has not been confirmed against every host.

## Parameters

| Parameter | Range | Default |
| --- | --- | --- |
| FFT Mode | Transient, All-round, Harmonic | All-round |
| Colour Map | Cyber, Viridis, Magma, Inferno, Plasma, Grayscale, Ice | Cyber |
| Display | Loop (locked), Scroll | Loop (locked) |
| Bars | 1, 2, 4, 8 | 1 |
| Anchor | bar 1 to 4 | bar 1 |
| BPM (no host) | 40 to 240 | 120 |
| Freeze | off, on | off |
| Info readout / Status line / Scale labels | off, on | off, off, off |
| Own title bar / Always on top (Windows) | off, on | on, on |
| Floor dB / Ceiling dB | -140 to -20 / -60 to 6 | -100 / -10 |
| Min Hz / Max Hz | 20 to 2000 / 1000 to 20000 | 20 / 20000 |
| Bias (tilt, dB per octave) | -6 to 9 | 3 |

## Status and limits

- Early version. Analysis, display and loop-locking work; it has not been through formal plugin validation (pluginval).
- Spectrogram columns are 1024 samples wide (about 21 ms at 48 kHz). For fine timing use the waveform, which has 32-sample detail.
- The colour maps are five-stop approximations of the real maps.
- Software (CPU) drawing only; a GPU path is not done yet.
- Windows x64 VST3 and standalone only. See [BUILDING.md](../BUILDING.md).

## Source map

| File | Role |
| --- | --- |
| `src/PluginProcessor.*` | Parameters, pass-through audio, host tempo and position |
| `src/AnalysisThread.h` | FFT, band mapping, waveform slices |
| `src/Shared.h` | Lock-free sample and column queues |
| `src/SpectrogramPanel.h` | The viewport: spectrogram, waveform, loop storage, zoom, scroll, grid, playhead |
| `src/PluginEditor.*` | The view with its overlay icons, checkboxes and settings panel, the own title bar, the host editor |
| `src/HostFrame.*` | Windows helpers: strip and restore the host title bar, drag, close, always on top |
| `src/CyberLookAndFeel.h` | The black and neon-purple look |

## Licence

AGPL-3.0-or-later, copyright (C) 2026 Loxive. See [../LICENSE](../LICENSE).

