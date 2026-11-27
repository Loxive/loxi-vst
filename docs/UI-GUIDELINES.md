# UI and behaviour guidelines

These rules come from **loxivision**, the reference implementation. Every plugin in this repository should follow them so the plugins look and behave like one family. Section 10 says how closely each plugin follows them today.

## 1. Principles

1. **The viewport comes first.** The main display fills the window edge to edge. There is no toolbar.
2. **Controls float inside the viewport**, small and out of the way, instead of living in a bar above or beside it.
3. **Text is opt-in.** Readouts, status lines and scale labels are off by default and have a checkbox each.
4. **Dark, neon purple, high contrast.** One accent family, used sparingly.
5. **Responsive.** In a small window everything but the viewport and a small logo gets out of the way.
6. **It remembers.** Zoom, scroll position, splitters and window size come back when the plugin reopens.
7. **The audio thread stays clean.** No allocation, locks or I/O on it. Analysis and drawing happen elsewhere.

## 2. Colour

Defined once (`CyberLookAndFeel.h` in loxivision, the matching palette in loxisatu). Never use literal colours elsewhere.

| Token | Value | Use |
| --- | --- | --- |
| `bg` | `#05030a` | window and viewport background |
| `panel` | `#0b0714` | panels, popups, raised surfaces |
| `purple` | `#b026ff` | main neon: frames, grid lines, borders |
| `deep` | `#5a0fa0` | dividers, tracks, secondary lines |
| `magenta` | `#ff2bd6` | active or locked state, waveform, hover highlight |
| `cyan` | `#00f0ff` | the live element only: playhead, ticked checkbox, meters. Sparing |
| `text` | `#e9d5ff` | normal text |
| `dim` | `#8a6bb0` | secondary text, tags |

White is for the logo and for text on a pressed or active control.

## 3. Type

- Monospace (Consolas), 11 to 14 px. Bold for labels and the logo.
- Logo: bold, white, with a glitch shadow (magenta offset +1,+1 at 35 % and cyan offset -1,0 at 30 %).
- Upper-case for labels and button text.

## 4. Shape

- **Cut-corner neon frames:** top-left and bottom-right corners are cut. A soft 4 px glow stroke at 18 % under a 1.2 px line at 90 %. No rounded corners on frames.
- Content inside a frame is clipped to the same cut outline.
- A faint CRT scanline overlay (every 3 px, 10 % black), pre-rendered once and redrawn from a cached image.

## 5. Layout

- **Viewport:** edge to edge, no margin.
- **Scrollbar:** flush with the bottom edge of the window, full width, 12 px.
- **Overlay controls, bottom right**, 5 px above the scrollbar and 8 px from the right edge:
  - icon buttons 24 x 24 (a text button such as the bar count is 34 wide), 4 px apart, right to left: gear, bars, freeze, lock;
  - checkboxes (Info, Status, Labels) in a row to the left of the icons.
- **Logo:** top right, inside the viewport (or in our own title bar, section 7).
- **Settings panel:** opens from the gear, anchored bottom right just above the icons, at most 380 px wide, scrollable when the window is short. It holds everything that is not an icon or a checkbox.
- **Compact mode:** under 480 px wide or 220 px tall the icons and checkboxes hide, leaving only the viewport and the logo. Hovering the bottom 64 px brings them back.
- **Splitters:** dragging the bar between two views resizes them. Dragging it past 5 % of either end snaps that view shut; a thin 8 px handle stays so it can be dragged back. The bar is drawn under the frame and pulled in from the corners when collapsed.

## 6. Controls

| Control | Rule |
| --- | --- |
| Icon button | drawn in code, neon frame, white glyph, brighter on hover; toggled = coloured frame |
| Checkbox | 14 px square, cyan tick when on, label to the right |
| Slider | thin line, diamond thumb, value box on the right, double-click resets |
| Dropdown | neon frame with a small triangle |
| Knob | arc track with a glow, pointer line, double-click resets |
| Tooltips | on every control, 450 ms delay |

## 7. Window behaviour

- **One window.** The plugin opens as the host's own plugin window and stays on screen until closed. No extra or placeholder windows.
- **Own title bar (optional, on by default on Windows):** the host's title bar is removed and replaced by a thin bar overlaid on the top of the viewport, with the logo, a drag area and a close button. The original frame is restored when the plugin closes. A settings checkbox turns it off at any time.
- **Always on top (optional, on by default):** keeps the window above the host's other windows. A settings checkbox turns it off.
- These two tricks depend on how the host builds its window and have only been tested in Standalone; treat host behaviour as unverified until checked.

## 8. Interaction

| Action | Gesture |
| --- | --- |
| Scroll | wheel, drag, or the scrollbar |
| Zoom | Ctrl + wheel, around the cursor |
| Zoom the secondary axis | Alt + wheel |
| Reset | double-click |
| Resize or collapse a view | drag the splitter |
| Fine control | double-click a slider or knob to reset it |

## 9. State and performance

- **Saved with the plugin state:** zoom, scroll position, splitter position, docked window size, overlay checkboxes, window options. Use plain keys in the plugin's value tree and clamp them on load.
- **Parameters:** every continuous parameter is smoothed; display settings are parameters so the host can save them.
- **Drawing:** repaint only when something visible changed; 30 Hz timer; nearest-neighbour scaling for large images; hover repaints only the small area it touches; no per-frame allocation.
- **Threads:** the audio thread copies samples into a lock-free queue and does nothing else. Analysis runs on its own thread and publishes finished frames. The interface reads the newest frame.

## 10. How closely each plugin follows this

| Rule | loxivision | loxisatu |
| --- | --- | --- |
| Palette, mono type, neon cut-corner frames, scanlines, glitch logo | yes | yes |
| Viewport edge to edge, no toolbar | yes | no: has a top row of dropdowns and a knob row |
| Controls floating bottom right, settings panel behind a gear | yes | no |
| Text overlays opt-in (Info, Status, Labels) | yes | not applicable yet |
| Compact mode | yes | no |
| Tooltips | yes | no |
| Own title bar and always on top | yes (Standalone-tested only) | no |
| Saves view state and window size | yes | no (parameters only) |
| Repaint only on change, cached overlays | yes | partly (meter and scope repaint at 30 Hz) |

loxisatu's layout differs on purpose for now: it is an effect with knobs, not a viewer. Moving it to this layout (a large transfer-curve and meter viewport, with knobs in a floating panel) is possible but is a design change, not a tweak.

## 11. Checklist for a new plugin

- [ ] Uses the palette tokens only, no literal colours
- [ ] Main display fills the window; no toolbar
- [ ] Icons and checkboxes bottom right; everything else in a settings panel
- [ ] Compact mode hides the overlays
- [ ] Text overlays off by default, each with a checkbox
- [ ] Tooltips on every control
- [ ] State (view, sizes, options) saved and restored
- [ ] Repaints only on change
- [ ] Nothing allocates or locks on the audio thread
- [ ] Builds from a clean checkout with the steps in `BUILDING.md`
