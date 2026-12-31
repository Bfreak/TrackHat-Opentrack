# CLAUDE.md: Trackhat OpenTrack (2026.1 port)

This repo is **OpenTrack 2026.1.0 + the Trackhat "sensor v2 / v3" feature set** (branch `main`; one line for Windows and Linux, see "Repository layout" in
`docs/trackhat/GITHUB-AND-ENVIRONMENT.md`).
It replaces the old Trackhat build (`trackhat-sensor-v2`, tags `trackhat-opentrack-3.1/3.2`, 2023-24).
The owner (James, trackhat.org) is not a C++ developer: **you do the compiling, building and testing**
and hand back something runnable. Prefer finished, tested artifacts over explanations.

## Start here
1. `docs/trackhat/STATUS.md`: what is done, what is blocked, what to do next. **Read first.**
2. `docs/trackhat/PORTING-NOTES.md`: what Trackhat features were carried over, deliberate differences,
   cherry-picked upstream commits. (Same file as `TRACKHAT-NOTES.md` in the branch.)
3. `docs/trackhat/WINDOWS-BUILD.md`: cross-compiling the Windows build from Linux (MinGW), incl. every gotcha hit.
4. `docs/trackhat/LINUX-BUILD.md`: Linux build + headless smoke test.
5. `docs/trackhat/CHANGELOG.md`: user-facing changelog, old Trackhat 3.2 -> this port.
6. `docs/trackhat/GITHUB-AND-ENVIRONMENT.md`: GitHub/fork situation and sandbox constraints.
7. `docs/trackhat/LINUX-MACOS-PLAN.md`: Linux/macOS viability and the plan for both builds.
8. `docs/trackhat/SETUP-WIZARD.md`: the first-run setup wizard, its calibration maths and curve presets.
9. `docs/trackhat/LINUX-USER-GUIDE.md`: for Linux testers (AppImage, sensor, Wine/Proton, X-Plane, uinput).
10. `docs/trackhat/USB-POWER.md`: USB selective suspend fix for sensor freezes (installer, `installer/usb-power.ps1`).
11. `docs/trackhat/TILT-RECORDER.md`: the tilt recorder (measurement before any sweep/tilt correction).

## Linux builds come from CI too (from 2026-12-08)
- `.github/workflows/trackhat-linux.yml` builds an AppImage on Ubuntu 22.04 for every push to `main` and work branches and tests it
  headless (screenshot modes under Xvfb) on Ubuntu 22.04/24.04, Debian 12, Fedora 41 and Arch. Look at the uploaded
  `linux-snapshots-*` PNGs to check Linux UI changes. Details: `docs/trackhat/LINUX-BUILD.md`.
- This PC has no Linux; nothing has run with the sensor on Linux yet.

## What makes this a "Trackhat" build (don't undo)
- `cmake/opentrack-variant.cmake`: Trackhat-only module list, ident `trackhat-v3`
  (settings dir: `~/.config/trackhat-v3` on Linux, `Documents\trackhat-v3` on Windows).
  Upstream removed the old `variant/` mechanism; this file replaces it.
- `opentrack/defs.hpp`: `UI_FORCED_TRACKER "neuralnet"`, `UI_FORCED_FILTER "accela"`, `UI_NO_*`, `UI_COMPACT_VIDEO_FEED`.
- `tracker-neuralnet/`: fixed 60 deg FOV, fixed 640x480@60 MJPEG, prefers camera named "TrackHat sensor" (first list
  entry; reopened live when the override changes), exposure presets (Auto/Near/Medium/Far/Custom, Auto = 4 is the default),
  advanced options hidden, defaults: head offset forward -70 / up -25 / right 0 mm,
  1 ONNX thread, model `head-pose-0.5-small.onnx` (0.2-small still shipped).
- `video-opencv/`: exposure presets, DirectShow camera settings; `compat/camera-names.cpp`: no device path appended to DShow names.
- `opentrack/software-update-dialog.cpp`: checks trackhat.org for `SOFTWARE-UPDATE-V3: <version>`.
- `logic/multi-protocol.*`: output goes to **all enabled protocols at once** (default: all except mouse emulation);
  managed in Options > Protocols (`gui/options-dialog.cpp`). There is no protocol dropdown on the main window.
- `gui/themes/midnight.qss` (default theme), `pose-widget/` (mannequin head, crosshair, reticle, brand font),
  `head-test/` (3D test window). See `docs/trackhat/STATUS.md` and `HEAD-TEST.md`.
- `opentrack/setup-wizard.*`: first-run setup wizard (sensor, head center calibration, hotkeys, curve presets);
  see `docs/trackhat/SETUP-WIZARD.md`. Check pages with `OPENTRACK_SETUP_WIZARD_SNAPSHOT=<dir>`.
- `opentrack/tilt-recorder.*` + `tilt-analysis.*`: Options > Tilt recorder (measures sensor tilt vs the person's own
  repeatability; changes nothing). See `docs/trackhat/TILT-RECORDER.md`. Pages: `OPENTRACK_TILT_RECORDER_SNAPSHOT=<dir>`;
  whole recording with a simulated head: `OPENTRACK_TILT_RECORDER_LIVE_TEST=<dir>`.
- `exposure_preset` enumerators are `range_near/range_far/range_medium` (NOT `near`/`far`: `<windows.h>` macros). Keep numeric values; profiles depend on them.

## Hard rules / gotchas
- OpenTrack **refuses to run as root**. Run it as a normal user (the sandbox used user `otr`).
- Upstream's top-level CMake forces `-march=native` for GCC unless `__otr_compile_flags_set` is defined.
  **Cross builds must pass `-D__otr_compile_flags_set=TRUE`** and set their own flags.
- ONNX Runtime must be **1.17.3**. On Windows it is loaded dynamically (`ORT_API_MANUAL_INIT` + QLibrary); on Linux/macOS it is linked.
- Windows MinGW builds need: `-D_stdcall=__stdcall -D_cdecl=__cdecl` and `-include scripts/windows-cross/sal-compat.h`
  (ORT headers use MSVC SAL annotations). `WrapVulkanHeaders` must be disabled to stop `/usr/include` leaking in.
- `tracker-neuralnet` model path helper `convert()` must return `std::wstring` on **all** `_WIN32` builds (not just `_MSC_VER`).
- Never `git checkout --theirs/--ours` blindly on header files while merging; it discarded edits once.
- Don't route around permission/policy denials (GitHub proxy, sandbox network allowlist). Report them and ask.

## Not verified yet (be honest about this in reports)
- Since 2026-11-17 the CI installer runs on the owner's real Windows 11 PC with a real TrackHat sensor, and the owner
  has tried the setup wizard and presets (2026-11-19). Only this one PC and sensor so far: beta testers (2026.1 Beta 2)
  are the first other machines.
- Not systematically checked: exposure presets on hardware, the head center calibration's accuracy, every output
  protocol with real games, other screen layouts.

## Building on this PC
- `scripts/windows-local/build.bat` builds and installs to `../build-local/install` (deps in `../deps`,
  see `docs/trackhat/WINDOWS-LOCAL-BUILD.md`). Use it to iterate; use CI for what users get.
- Head-tracking test window: `docs/trackhat/HEAD-TEST.md`. To check scenes visually, run with
  `OPENTRACK_HEAD_TEST_SNAPSHOT=<dir>` and look at the PNGs.
- To check any UI change, run with `OPENTRACK_UI_SNAPSHOT=<dir>` (add `OPENTRACK_UI_SNAPSHOT_START=1` to start
  tracking for 3 s with the sensor) and look at the PNGs. You can't see the app otherwise.
  `OPENTRACK_UI_SNAPSHOT_SWAP_CAMERA=<name part>` also switches the camera while tracking. `qDebug` output is not
  visible in this build. `start_tracker_()` blocks ~0.6 s (model load); the camera then opens on the tracker thread and
  `ITracker::is_starting()` stays true for ~6-7 s, so schedule test steps after that (`_START` writes `start.txt`).
- The local build has no vJoy and no OSC; a change that touches them needs a CI run.
- **HKCU is virtualised for processes Claude starts** (the desktop app is MSIX-packaged): registry reads/deletes from a
  Claude shell don't reach the owner's real settings. Use a `.bat` started through Explorer for real registry work and
  for "what the owner sees" launches. See "Registry is virtualised" in `docs/trackhat/GITHUB-AND-ENVIRONMENT.md`.

## VS Code workflow (from 2026-11-12)
- The owner works in VS Code with the Claude Code extension, in this repo folder.
- `.vscode/tasks.json` has the tasks (Terminal > Run Task; Ctrl+Shift+B builds): Build, Reconfigure and build, Run,
  Build and run, UI screenshots (self-test), UI screenshots with live tracking, Test-scene screenshots, CI status.
  Screenshots land in `../build-local/snapshots/`.
- `.vscode/settings.json` points IntelliSense at `../build-local/compile_commands.json`. CMake Tools is not used:
  it would configure its own build folder.
- Don't use shell heredocs to write files with backslashes or `\n` escapes (they get mangled on this PC); use the
  Write/Edit tools or a script file.

## Windows builds now come from CI
- Work on a `fix/<topic>` or `feature/<topic>` branch, draft PR into `main`; release by pushing a tag
  `trackhat-opentrack-<version>` on `main` (both platforms land on one draft release). `trackhat-2026.1` is being
  renamed `main` (2026-12-31, owner step on GitHub); branch layout: `docs/trackhat/GITHUB-AND-ENVIRONMENT.md`.
- Push to `origin` (https://github.com/Bfreak/TrackHat-Opentrack). `upstream` is
  opentrack/opentrack, fetch-only (push URL `DISABLED`); never push or open PRs there. The workflow
  `Trackhat Windows (MSVC)` uploads the installer and a portable zip as artifacts
  (`gh run list -R Bfreak/TrackHat-Opentrack`, `gh run download <id> -R Bfreak/TrackHat-Opentrack`).
- This machine is the owner's Windows 11 PC. It has `gh` signed in as `Bfreak`, VS 2022 Build Tools
  (MSVC 14.44), an RTX 3090, and the local deps described above.

## Conventions
- Commit messages: imperative, scoped like upstream (`tracker-neuralnet: ...`, `video/opencv: ...`).
- Keep Trackhat-specific changes isolated and listed in `docs/trackhat/PORTING-NOTES.md`; prefer upstream's implementation when behaviour is equivalent.
- Update `docs/trackhat/STATUS.md` whenever state changes.
