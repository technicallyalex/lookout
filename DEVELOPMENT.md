# lookout for OBS

Independent Windows OBS 33+ plugin for private monitoring cards and alerts. It
has no dependency on the separate Recording Folder dock.

## Dock and settings

The icon-only dock defaults to Toggle panels and Settings. The dock shows overlay
status and wraps its buttons to fit. Use **Controls → Dock buttons** to add,
remove or reorder buttons, switch between icons and labels, or restore defaults.
The dock's Settings button and OBS's **Tools → lookout Settings** open the same
Qt Quick window. Its palette follows **Panels → View**. The Windows 11 caption
uses the same colors. Placement is under Overlay, and Shortcuts is under Controls.
Changes save immediately. Turn on Edit panel placement to move cards or grab
a lower-right resize grip. Precision Placement keeps pixel dimensions,
insets and snapping visible on that page. The window uses a stable size when
switching pages. Narrow layouts offer section shortcuts and scrollable content.

## Layout and presentation

- **Panel visibility** defaults to **Alerts only**. Choose **Always** for continuous display or **Off** to disable panels and alerts.
- **Panels → View → Show thumbnail** includes the live OBS program output at
  the same preferred size in Full and Minimal. Under **Panels → Sources**,
  position it above, below, or beside the metrics.
- Preview beside **Show alert symbol on thumbnail** displays a sample storage
  warning icon on the live thumbnail for 10 seconds without changing either setting.
- Metrics contains universal Recording, Storage, Streaming, Encoder, Virtual
  camera, Network and Replay buffer choices. A choice applies to its text row,
  status icon, graph, and matching output series. With no selected metrics, no
  empty metric cards remain. Alert monitoring is configured separately in Alerts.
- CPU usage and memory usage report the OBS process. Disk full in estimates
  remaining recording time from free space and recent measured recording
  throughput. These metrics have individual toggles and icons.
- **Panel detail** switches between Full, Minimal and Icons. Full uses the
  individual thumbnail, stat, graph and audio settings. Minimal shows
  recording status, disk capacity and one selected mixer source. Icons uses
  glyphs and gauges for those readings and active alerts. All three share
  the same saved panel settings.
- Placement groups display, anchor, four size presets, one custom scale and saved
  positions. Individual card grips resize that card without scaling the others.
  Reset position restores the selected anchor. Position presets include card
  positions, widths, scale and snap settings.

Each thumbnail, stats group, graph and alert callout has its own rounded surface,
with consistent spacing and borders. There is no global panel background.

## Graphs and bitrate

**Panels → Metrics** groups text stats, icons, and graph controls. Full view
has separate session and performance cards. Choose Off, Mini, or Full for each
graph independently. Both graph sizes can appear together.

The bitrate graph remains visible when enabled. Active recording and streaming
outputs share a dynamic scale, with one line per active output. The replay
graph plots estimated fill from 0 to 100%. A full rolling buffer isn't an alert.

OBS 33 exposes encoded-packet callbacks and replay limits, but no exact buffer
occupancy getter. lookout keeps bounded GOP metadata (sizes/timestamps only;
never packet payloads) to estimate retained duration and bytes. It waits for a
keyframe and starts tracking when attached, so a buffer already running at attach
time needs time to converge. The UI explicitly labels this as estimated fill.
Source: https://github.com/obsproject/obs-studio/blob/33.0.1/plugins/obs-ffmpeg/obs-ffmpeg-mux.c

Graph controls cover disk space, skipped frames, dropped frames, CPU usage, memory
usage, time until the recording disk fills, bitrate and replay buffer. Clear
history clears all of these histories, which are bounded to fifteen minutes.

Panels separates Panel theme, Chart style and Chart detail. Follow OBS
uses the active OBS palette and disables the separate Appearance selector.
Switching back to another color preset restores your saved appearance preference.
Limestone, Rosewater, Celadon, Cobalt and Saffron ship with light and dark variants.
Filled area, Columns and Sample dots can pair with any palette. Columns show
the highest captured value in each horizontal interval.
Choose Axes and time or Time only for chart labels.
Card opacity controls surface transparency.

## Alerts

Under **Recording drive**, **Warn at free space (%)** accepts 1–99% and defaults
to 10%. Low free space triggers at or below this value while space remains.
A full or unavailable drive triggers a critical alert.

Under **Automatic alerts**, **Encoding lag** and **Stream connection** warn
when OBS skips or drops at least 2% of frames in the latest sample.
Stream disconnections also trigger a critical alert.

Alert colors are applied to the affected readings, graph headers, notices,
and warning indicators. Each theme provides contrasting warning and critical
defaults. Overrides are saved by theme and light or dark appearance. Previews
demonstrate the colors without changing measured values or generating real alerts.

**Dismiss live alerts** hides ongoing problems for 1 minute. Recovery cancels
the reminder. A new problem appears immediately. Reconnection, stream error
and output notices last 6 seconds. **Reveal panels on start or stop** covers
recording, streaming, virtual camera and replay buffer.

**Preview** runs for 10 seconds, including when **Panel visibility** is **Off**.
Use **Stop preview** to end it early. **Show alert colors** opens the color
controls. **Use theme colors** restores the current theme defaults.

Disk checks run on a worker every ten seconds. Output-health/bitrate samples run
every two seconds. Warnings rearm after recovery.

## Transitions and rendering

Choose Instant, Fade, Flash, Slide, Blur or Fall under Overlay → Transitions.
Use Preview beside the selector to play the selected show and hide transition.
Instant is the default. Fall drops the cards into their saved positions on show.
On hide, cards tumble, bounce against each other and the display edges, then
fade out. Cards stay on the same capture-protected window during transitions.
The live thumbnail uses its GPU texture on show and retains its final frame
through the exit. Placement editing and capture-privacy changes take effect
immediately. Hover hiding uses the selected transition on the hovered card or
every card. A visible Windows cursor can trigger it in a borderless game, even
when confined to the game window. **Use hidden Windows pointer** opts into
hover when a game draws its own cursor but still moves the Windows pointer.
Suppressed and point-locked cursors leave panels visible. A game that tracks
its cursor independently of the Windows pointer needs a manual shortcut.

## Native OBS hotkeys

The Shortcuts page edits lookout’s native OBS bindings directly. It includes
show, hide and toggle actions, panel detail and visibility, thumbnail and volume
controls, capture visibility, layout cycling and editing, alert dismissal, and
opening settings. Existing lookout hotkey IDs retain their assignments.

## Capture and game compatibility

**Include in recordings and streams** is off by default. Private mode applies
Windows capture exclusion to lookout’s panel window. lookout leaves OBS
sources, scenes, and capture methods as configured. Private panels pause when a
visible Display Capture source uses Automatic or Legacy (DXGI), or when Windows
cannot verify exclusion. Windows 10 2004+ is required for exclusion.

Use borderless fullscreen for the most reliable visibility. Windows Fullscreen
Optimizations can let compatible fullscreen games display desktop overlays.
When Windows reports exclusive fullscreen, lookout pauses the panels, effects,
and live thumbnail transfers until the desktop overlay can resume.

## About and artwork

About contains the lookout mark, build version, patch notes, and update controls.

## Build, installation and QA

Close OBS and run `install-lookout-<version>.exe`. Start OBS, then open
**Docks > lookout**. The installer verifies and replaces only the lookout plugin
folder. Saved settings, hotkeys, presets, and the separate Recording Folder dock
stay in place. There is no separate Qt installation or download on first run.

For portable installation, extract the `lookout` folder from the ZIP and
place the whole folder under `C:/ProgramData/obs-studio/plugins/` with OBS closed.
Keep its `ui` folder beside `lookout.dll`. A DLL-only copy is incomplete.

Build the native integration and isolated QML renderer with their own SDKs:

```powershell
cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH="PATH_TO_OBS_SDK;PATH_TO_OBS_QT"
cmake --build build --config RelWithDebInfo
cmake -S quick -B build-quick -A x64 -DCMAKE_PREFIX_PATH="PATH_TO_PRIVATE_QT_SDK"
cmake --build build-quick --config RelWithDebInfo
```

Use `installer/package.ps1` with CMake, the private Qt SDK, Visual C++ runtime
directory and Qt license directory to produce the installer and portable ZIP.
The setup window follows the Windows light or dark theme. It waits for OBS to
close before proceeding and reports the installer's file checks, staging and
replacement steps.

Run the packaged installer with `--preview-dir <folder>` to capture the native
installer client and its controls in a hidden window. It covers install, update,
OBS still open, waiting, progress, completion and error in both themes at 100%
and 150% scale. The `motion` subfolder captures outgoing and incoming page
content, progress message changes, the progress highlight and reduced motion.
Use `--verify` to check the embedded package without installing it.

Run `tests/verify-installer.ps1` with the installer, its matching portable ZIP,
and a report directory for hidden setup captures, argument validation, and payload
verification. Pass a previous portable ZIP as `-PreviousPackage` to also test
fresh installation and replacement in isolated directories. The deployment
checks require OBS to be closed.

The private QML window uses the OBS Direct3D 11 adapter and a shared GPU texture
for the live thumbnail. The dock, OBS hotkeys and telemetry stay native. Settings and charts use Qt Quick.

From the lookout source directory, use the test runner after configuring the build
directories above:

```powershell
./tests/verify.ps1               # Incremental build and all screenless tests
./tests/verify.ps1 -Scope Quick  # QML settings, overlay rendering, transitions, and updater
./tests/verify.ps1 -Scope Native # OBS integration, placement, and telemetry
./tests/verify.ps1 -Scope Quick -Snapshots  # Save sample settings and overlay images
./tests/verify.ps1 -Scope All -Snapshots    # Also capture all production panel themes
```

Routine QA uses Qt's screenless platform. You can leave OBS open, and the tests
do not use the desktop, mouse, or active OBS setup. The Quick suite renders the
actual QML settings and overlay with sample data, checks rendered pixels and
card visibility, and fails on runtime warnings. It uses a thumbnail placeholder
in the sample scene. Each run writes JUnit reports to `build/qa/`. With
`-Snapshots`, the same folder contains PNGs rendered from the fixtures for
visual review, including both themes at wide and compact widths. See
[`docs/visual-design-qa.md`](docs/visual-design-qa.md) for the design review matrix.

After packaging changes to the live GPU thumbnail, capture exclusion, or Windows input and focus, use
`./tests/verify.ps1 -Scope Desktop -AllowDesktopInteraction` when the desktop
is free. This isolates OBS in a test harness but uses Windows capture and
desktop input. It saves evidence under `build/desktop-qa/`. Game compatibility
and live streaming remain environment-specific checks.

Panel-style QA covers 180 theme/mode/width/scale combinations under simulated
OBS global font/text rules, plus gradient contrast, rounded alpha and opacity.
QML panels receive an explicit palette, and dock and settings controls keep their
native OBS styling. Presentation controls never change the master visibility setting. Older
format, icon and graph preferences migrate to the unified controls.

## Backlog

- [x] Add a Volume Levels panel that shows live audio levels for selected OBS mixer sources.
