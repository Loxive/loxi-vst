# Changelog

Every deployed build gets a new version number. The number is set in each plugin's `CMakeLists.txt` (`project(... VERSION x.y.z)`), shows inside the plugin, and has an entry here.

**Rule:** every update we install bumps the minor number (0.14 becomes 0.15). A pure bug-fix build may bump the last number instead (0.14.1). Update the version and this file in the same change.

Versions up to 0.14.0 (loxivision) and 0.3.0 (loxisatu) were numbered after the fact, from the build timestamps of 27-28 November 2026. The first two loxivision entries are early copies and are only approximately dated.

## loxivision

| Version | Date | What changed |
| --- | --- | --- |
| **0.16.0** | 28 Nov 2026 | Default loop length is 1 bar; the plugin window hides when the host is minimised and returns when it is restored (tied to Always on top) |
| 0.15.0 | 28 Nov 2026 | "by loxive" after the name in a thin neon-glow face; name box widened |
| 0.14.0 | 28 Nov 2026 | Name and version in a box at the top centre (the box drags the window); the full-width top bar is gone; version number shown in the plugin |
| 0.13.0 | 28 Nov 2026 | Sample-accurate waveform (1,024 slices per column, 16-bit storage) with a coarse level for wide views; zoom down to single samples; connected line with sample dots when zoomed in |
| 0.12.0 | 28 Nov 2026 | Always on top (Windows), with a checkbox in settings |
| 0.11.0 | 28 Nov 2026 | Own title bar and close button; one window by default (no mini placeholder window) |
| 0.10.0 | 28 Nov 2026 | Third checkbox, Labels (frequency scale, bar numbers, amp tag); checkboxes moved bottom right |
| 0.9.0 | 28 Nov 2026 | Info and Status readouts hidden by default, behind two checkboxes |
| 0.8.0 | 28 Nov 2026 | Icons moved bottom right above the scrollbar; settings panel z-order fix |
| 0.7.0 | 28 Nov 2026 | Edge-to-edge viewport, overlay icons (lock, freeze, bars, gear), settings panel, compact mode |
| 0.6.0 | 28 Nov 2026 | Detached floating window option, saved view state and window position, frame drawn above the splitter, collapse either view by dragging the splitter |
| 0.5.0 | 27 Nov 2026 | Performance pass: repaint only on change, 30 Hz, cheaper image scaling, cached overlays |
| 0.4.0 | 27 Nov 2026 | Bars (1, 2, 4, 8), anchor bar, fallback BPM; playhead follows the host playbar |
| 0.3.0 | 27 Nov 2026 | Loop-locked display: data stored by position in the bar loop, scroll and zoom anywhere without slipping |
| 0.2.0 | 27 Nov 2026 | Renamed loxivision; black and neon-purple look; scrollable and zoomable history; draggable splitter |
| 0.1.0 | 27 Nov 2026 | First build (named vst1): pass-through analyser, spectrogram and waveform strip |

## loxisatu

| Version | Date | What changed |
| --- | --- | --- |
| **0.3.0** | 28 Nov 2026 | High-pass and low-pass filters (12 or 24 dB/oct, before or after the drive); version shown in the plugin |
| 0.2.0 | 27 Nov 2026 | Black and neon-purple restyle |
| 0.1.0 | 27 Nov 2026 | First milestone: one band, five styles, oversampling and ADAA, original orange look |


