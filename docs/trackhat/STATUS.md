# Status (as of 2026-12-31)

Read this first, then `CLAUDE.md`. The top sections are current; sections further down are dated history.

## Now: one `main` branch for Windows and Linux (2026-12-31)
- The main line now includes the Linux work (`trackhat-linux` merged). Every push builds Windows and Linux; a tag
  `trackhat-opentrack-<version>` makes one draft release with both. Layout and how to update an old clone:
  "Repository layout" in `GITHUB-AND-ENVIRONMENT.md`.
- **Owner steps pending (GitHub web UI; cloud sessions may not rename or delete branches):** rename
  `trackhat-2026.1` to `main`; rename `trackhat-mediapipe-prototype` to `experiment/mediapipe`; delete
  `trackhat-setup-wizard`, `trackhat-linux`, `trackhat-linux-xs8q55`, `master`. After the rename, remove
  `trackhat-2026.1` from the `branches:` lists in both workflows.
- USB selective suspend fix (Windows) merged (PR #3). Tilt recorder: this branch, `feature/tilt-recorder`
  (`TILT-RECORDER.md`, PR #4). `experiment/mediapipe` (PR #1).
- Nothing new is released: the latest release is still Beta 2 (Windows only). The next tag would be the first
  release with Linux.

## Tilt recorder (2026-12-17, branch `feature/tilt-recorder`)
- Options > **Tilt recorder...**: 3 guided rounds (still, yaw, pitch, roll sweeps; about 2.5 min) of the raw pose;
  reports how much each axis moves with another and whether that is the same every round (sensor tilt: worth
  correcting) or not (the person). Saves .csv + .txt in `<settings>/tilt-recordings`. Changes no settings.
  `TILT-RECORDER.md`.
- Checked on Linux (Xvfb) with synthetic data and a full simulated recording; **not run with the sensor, not run on
  Windows** (CI builds it). Thresholds are first guesses.
- Next: owner (and testers) record with the sensor level and deliberately tilted, then decide on the correction.

## USB selective suspend fix for sensor freezes, Windows (2026-12-31, on `main` from `fix/usb-selective-suspend`)
- Not in Beta 2 (the latest release). The installer turns USB power saving off for the TrackHat sensor only
  (`installer/usb-power.ps1`; task ticked by default; Start-menu "TrackHat sensor - USB power fix"; reverted on
  uninstall). Linux isn't affected in practice (see `USB-POWER.md`).
- Checked: `installer/test-usb-power.ps1` (fake device list, registry and WMI: apply, re-apply, revert, refused
  port, no sensor; 23 checks; in Windows CI); CI dry runs on Windows. **Not run on a real Windows PC or with the
  sensor, and not yet shown to stop the freezes.**

## Linux AppImage (2026-12-08; on `main` since 2026-12-31)
- Branch `trackhat-linux` = `trackhat-2026.1` (Beta 2) + Linux work (milestones L1-L3 of `LINUX-MACOS-PLAN.md`):
  CI workflow `trackhat-linux.yml` builds an AppImage on Ubuntu 22.04 and tests it headless on Ubuntu 22.04/24.04,
  Debian 12, Fedora 41 and Arch; camera list and exposure fixes for V4L2; libevdev joystick off by default.
  See `LINUX-BUILD.md`; testers' guide `LINUX-USER-GUIDE.md`.
- Merged into `main` on 2026-12-31. Not tagged or released yet; the AppImage is a CI artifact.
- **Never run with the TrackHat sensor on Linux** (milestone L4, needs the owner or a beta tester on a Linux PC):
  sensor listed once and first, ~60 fps, every exposure preset, a Proton game via the Wine output, X-Plane plugin.

## Goal
Trackhat's custom OpenTrack, rebuilt on OpenTrack 2026.1.0 and released as **TrackHat opentrack 2026.1**
(the earlier "3.3" name was dropped). The owner (James) is not a C++ developer: Claude builds, tests and hands back
something runnable.

## Now: 2026.1 Beta 2 for beta testers (2026-11-20)
- `trackhat-setup-wizard` merged into `trackhat-2026.1` (fast-forward) and tagged `trackhat-opentrack-2026.1-beta2`.
- GitHub release "TrackHat opentrack 2026.1 Beta 2" (pre-release) **published 2026-11-19 21:35 UTC** with the CI
  installer and portable zip (run 44612603344); text = `RELEASE-NOTES-2026.1-beta2.md`. Its "Reporting problems"
  section doesn't name a contact yet. Link for testers:
  https://github.com/Bfreak/TrackHat-Opentrack/releases/tag/trackhat-opentrack-2026.1-beta2
- trackhat.org advertises `trackhat-opentrack-3.2`, so no 2026.1 build shows an update prompt; leave it for the
  beta. Beta 1 builds can't be notified of Beta 2 by the site (same version number); from Beta 2 on they can.
- The owner has used CI installers of this branch on this Windows 11 PC with the sensor (setup wizard, presets,
  tracking); see the sections below for what is still untested.
- `trackhat-mediapipe-prototype` doesn't have the setup wizard, the new defaults or "starting..." yet.

## Where things are (older notes, 2026-11-12)
- **Repo:** `Documents\TrackHatOpentrackProject\opentrack-trackhat` on the owner's Windows 11 PC.
  Remote `origin` = https://github.com/Bfreak/TrackHat-Opentrack (push here). Remote `upstream` = opentrack/opentrack, fetch-only
  (push URL `DISABLED`); `gh` defaults to the fork. Branch layout and rules: `GITHUB-AND-ENVIRONMENT.md`.
- **Branch:** `trackhat-2026.1` is the release branch and holds everything. `trackhat-head-test` and `trackhat-ui-theme`
  are fully merged into it (fast-forward) and can be deleted, locally and on the fork.
- **Release:** tag `trackhat-opentrack-3.3` at `abb0eb8e`. Installer `trackhat-opentrack-3.3-win64-setup.exe`
  (165 MB, sha256 starts `25d9399d`) is in `Documents\TrackHatOpentrackProject\release\` and in the artifacts of
  https://github.com/Bfreak/TrackHat-Opentrack/actions/runs/42810744050. Claude tagged it final without asking first, so the
  installer carries the release name; the owner hasn't confirmed 3.3 as final.
- **Not published.** trackhat.org still advertises `trackhat-opentrack-3.2`. To publish: upload the installer, then set
  the website line to `SOFTWARE-UPDATE-V3: trackhat-opentrack-3.3` (3.2 installs are notified as soon as it changes).
- **Local build:** `scripts\windows-local\build.bat` → `..\build-local\install\opentrack.exe` (deps in `..\deps`,
  see `WINDOWS-LOCAL-BUILD.md`). It has no vJoy and no OSC; those only build in CI.
- **CI:** `.github/workflows/trackhat-windows.yml` builds on every push to `trackhat-*` branches
  (about 10 minutes, installer + portable zip as artifacts; run it manually with `release_tag` to attach them to a release).

## Crash on Start in every Windows build up to the 2026.1 beta - FIXED 2026-11-17
Found by running the beta's portable zip on this PC with the sensor (`OPENTRACK_UI_SNAPSHOT_START=1`):
1. `onnxruntime.dll` was installed next to the exe, but the tracker loads it from `modules\` -> abort (0xC0000409).
   The local build only worked because Windows' own `onnxruntime.dll` (1.17 "germanium") had been copied into `modules\` by hand.
2. The shipped SDK `vJoyInterface.dll` corrupts the heap with vJoy driver 2.1.9.1 (installed here) -> 0xC0000374.
   vJoy output is on by default, so anyone with that driver crashed.
Fix: see PORTING-NOTES "Windows runtime DLLs". The 3.3 / 3.3.1 installers were built the same way and very likely crash too
(not run).
- **Workflow:** from 2026-11-12 the owner works in **VS Code** (Claude Code extension). Tasks are in `.vscode/tasks.json`
  (Terminal > Run Task): build, run, UI self-test, scene screenshots, CI status.

## Owner's fixes of 2026-11-11/12 - DONE, NOT COMMITTED
Built locally and checked with the self-test (see "Verified"). Not committed, pushed or tagged yet: next, decide with the
owner whether to move the `3.3` tag or tag `3.3.1`.
1. **Camera override takes effect while tracking** (`tracker-neuralnet/ftnoir_tracker_neuralnet.cpp` `run()`): the tracker
   thread compares the setting with the camera it opened and reopens the camera when it changes. Tracking is not
   restarted (owner's choice). The tracker is forced to neuralnet, so "changing the tracker" means changing this camera.
2. **Sensor is the default camera**: when "TrackHat sensor" is detected it is the first entry of the Camera override list;
   otherwise the first entry is `Default (first camera)`. Empty, `Default (first camera)` and `TrackHat sensor` all mean
   "sensor, else first camera"; a saved camera that is missing also falls back to the sensor.
3. **Exposure preset "Auto"** (`exposure_preset::automatic` = 4, the new `DEFAULT`; listed first): same TrackHat image
   settings, with `CAP_PROP_AUTO_EXPOSURE` 1 (DirectShow) / 3 (V4L2). Profiles that saved a preset keep it; the owner's
   `default.ini` has `exposure-preset=3` (Medium).
4. **Pose preview**: head, crosshair and reticle at 60% size (`head_scale`), on-screen travel unchanged; drawn at 80% opacity.
5. **Profile box** reads "Profile (Stop tracking to change profile)" while tracking.
6. **Window title** is always "TrackHat Opentrack".

## What 3.3 contains (all merged)
- **Port:** 2026.1.0 + 3-way merge of `trackhat-sensor-v2` + cherry-picked upstream fixes. See `PORTING-NOTES.md`.
- **Update check:** version comes from `trackhat-opentrack-*` tags; the dialog only appears when trackhat.org advertises a
  higher version (`opentrack/software-update-dialog.cpp`). Pre-releases (`-rcN`) are offered the matching final.
- **Head-tracking test window** (`head-test/`, `HEAD-TEST.md`): Cockpit (FlightGear C172P, GPL-2.0+), Race car
  (Khronos CarConcept, CC-BY 4.0), Soldier (Poly Haven CC0 props); PBR renderer with shadows; 77 MB of assets.
- **Midnight theme** (`gui/themes/midnight.qss`, default; `OPENTRACK_THEME=none` for the old look). Chosen by the owner
  from three prototypes; the other two were removed.
- **Main window:** Profile is a full-width row with a "+" button for new profiles; no Output box.
- **Output to all protocols at once** (`logic/multi-protocol.*`): default is everything except mouse emulation, stored per
  profile as `protocol-enabled-<module>` in the `modules` section (the old `protocol-dll` key is ignored). A protocol
  that can't start is skipped and reported, never blocking tracking. vJoy's "driver problem" message box was removed.
- **Options > Protocols** (third tab, `gui/options-dialog.cpp`): checkbox, status and Settings per protocol; a warning
  before mouse emulation is enabled, listing missing pause/stop shortcuts. Changes apply at the next tracking start.
- **Pose preview** (`pose-widget/`): vector perspective grid; mannequin head without a neck; 3D crosshair hidden where the
  head covers it; reticle ring with two markers circling every 8 s, which stop and turn red when paused
  (`pipeline::is_enabled()`); when stopped, "tracking stopped" in Kinishinai NBP (CC BY-SA 3.0, `pose-widget/fonts`).
- **Installer:** Inno Setup, MSVC runtime bundled app-locally, Qt TLS/image/style plugins added, named `<version>-win64-setup.exe`.

## Verified, and how
- Local build on the owner's PC (RTX 3090, Windows 11), reviewed through screenshots:
  - `OPENTRACK_UI_SNAPSHOT=<dir>` saves the main, Options, Protocols, Mapping and test windows, the mouse warning, and the
    pose preview in every state (`head-*.png` at real size, `big-*.png` enlarged), then quits.
  - Add `OPENTRACK_UI_SNAPSHOT_START=1` to start tracking for 3 s first (needs the sensor).
  - It also saves `options-tracker.png` and the window title in `title.txt`.
  - Add `OPENTRACK_UI_SNAPSHOT_SWAP_CAMERA=<part of a camera name>` (with `_START`) to switch the camera override to that
    camera and back while tracking (`swap-*.png`, `swap.txt`; takes about 40 s).
  - `OPENTRACK_HEAD_TEST_SNAPSHOT=<dir>` renders each test scene from six poses and writes frame times to `log.txt`.
  - This build drops `qDebug` output; to trace the tracker, write to a file temporarily.
- 2026-11-12, owner's fixes, with the real sensor: title "TrackHat Opentrack"; Profile title suffix while tracking; smaller
  translucent head; camera list starts with "TrackHat sensor". A temporary trace showed the camera swap working while
  tracking: sensor -> LifeCam Studio (frames flowed) -> sensor (back at ~60 fps). **Each camera open takes about 8 s**
  inside `cam->start` (DirectShow); the sensor took as long at tracking start before this change. During a swap the
  UI stays responsive but there is no pose.
  `CAP_PROP_AUTO_EXPOSURE`=1 through DirectShow brightened two 640x480 cameras (idx 0, 2) from a dark manual exposure
  (checked with Python OpenCV 5.0, not the app's 4.10); a third camera didn't support it.
- 2026-11-10 self-test with the real sensor: tracking started, the head followed the live pose; FlightGear, freetrack
  and UDP "Active", SimConnect "Not available: Install FSX/Prepar3D SimConnect SDK", mouse "Off"; the warning appeared.
- The owner ran the first version of the test window with live tracking: "works beautifully" (before the scene upgrade).

## Not verified (say so in reports)
- The **3.3 installer has not been run** by anyone, on any PC. Nothing was tested on a clean PC without the VC++ redist.
- No **game** has been tried with several protocols on at once. vJoy and OSC only compile (CI); never run.
- The red paused markers were only seen in a rendered frame, not while pausing live.
- The upgraded test scenes, the Midnight theme and the final head have not been confirmed by the owner in the running app.
- Exposure presets on real hardware, including Auto inside the app; tracking quality of `head-pose-0.5-small` vs `0.2-small`.
- The camera swap was not watched in the video preview (the Options window covers the main window during the self-test,
  so the preview isn't updated); the owner hasn't tried it.
- The camera list without the sensor plugged in ("Default (first camera)").
- Performance of the test window on integrated graphics; machines without OpenGL 3.3. Linux: the 2026-11-16 build ran only
  headless (no camera, no Wine/X-Plane outputs built). macOS: never built.

## First-run setup wizard - BUILT 2026-11-18, REVISED 2026-11-19, NEEDS THE OWNER'S LIVE TEST
2026-11-19 (owner's first test): logo, fixed size and larger text, keeps its position, presets start on 1:1 and
start straight from 0, axis pictures, new deadzone step, X inverted by default, Accela defaults from the owner.
All pages render (checked with `OPENTRACK_SETUP_WIZARD_SNAPSHOT`). Not tried with a person in front of the sensor:
the head center calibration, hotkey capture from the wizard, and the presets changing the view live. See `SETUP-WIZARD.md`.
2026-11-19 evening: "doesn't open after a clean install" was not a code bug. The owner's real registry still had
`trackhat-setup-wizard-done=true`, because the earlier clean-ups ran inside the Claude desktop app's virtualised
registry (see `GITHUB-AND-ENVIRONMENT.md`). Real keys removed (backup in `cleanup-backup-2026-11-19-real`),
5e36957 reinstalled, and the wizard checked to open when started from the Start menu shortcut through Explorer.
2026-11-19, owner's second test: roll inverted by default (like X); presets are straight lines, and the deadzone
step became a "gentle start" (None/Small/Medium/Large ease-in point, `SETUP-WIZARD.md`). Pages checked with snapshots.

## "starting..." while tracking starts - DONE 2026-11-19
The pose preview shows "starting" with dots appearing one by one (0.4 s each) from the Start click until the tracker
is going. The neural-net tracker now opens the camera on its own thread, so the UI no longer freezes for it: Start
returns after ~0.6 s (model loading) instead of ~4 s. "Going" = a frame arrives without waiting for the start-up
exposure writes (`ITracker::is_starting()`, a Trackhat addition). Measured with the sensor (UI self-test with
`_START`, `start.txt`): ~6.7 s from click to going. With no camera at all Start still fails at once ("Couldn't open
the camera"); a camera that can't be opened yet (busy) is retried every second and "starting..." stays up meanwhile.

## Known rough edges (noticed, not fixed)
- Start still takes ~4 s with the sensor (measured 2026-11-18, timing marks in the app; ~6.7 s to the first full-speed
  frame measured 2026-11-19, now shown as "starting..."): camera open ~1 s, then the exposure controls. `set_exposure()` writes ~10 UVC controls at ~0.1 s each (~1.5-1.9 s a round) and `writes = 3`
  (Stanislaw Halik, 2024, "try harder to set exposure on startup") repeats the round on the first three frames, so the
  first frames after Start also stall. Fewer rounds would be faster, but nobody has checked whether the sensor then
  keeps its exposure; test on the sensor before changing it.
- The UI self-test (`OPENTRACK_UI_SNAPSHOT`) writes `HKCU\Software\Freetrack`, `NaturalPoint` and an empty `trackhat-v3`
  key even with every output off and a portable profile; cause not found. Matters for clean-PC tests.
- Pose preview, front view: the eye sockets read as one dark band across the face.
- While tracking, the "Preview" checkbox sits near the reticle's lower marker.
- Protocol names in the tab come from the modules as they are ("mouse emulation", "freetrack").
- The installer has no `ArchitecturesInstallIn64BitMode`, so the 64-bit build installs to `Program Files (x86)`. Left alone
  because 3.2 used the same script; confirm where 3.2 installs before changing it, so an upgrade replaces the old copy.
- The installer is unsigned (SmartScreen warning).
- `variant/default/_variant.cmake` and `todo.md` are still in the tree (unused; the notes say they were dropped).
- GitHub downloads and pushes were flaky at times ("Could not resolve host"); retrying worked.

## Later ideas
- Linux and macOS builds: assessed and planned in `LINUX-MACOS-PLAN.md` (Linux: do it; macOS: owner decides).
- Upstream commits not taken (DBus, V4L2 ioctl workaround, OpenCV 5 fixes).
- Apply protocol changes without restarting tracking.

## History
- 2026-11-08: moved from a cloud chat to Claude Code on this PC; fork created; MSVC CI; update-check fix; `3.3-rc1`;
  test window built and upgraded; Midnight theme chosen.
- 2026-11-10: all-protocols output, Protocols tab, new pose preview; merged; tagged `3.3`; installer built.
- 2026-11-11: owner listed four fixes (above); interrupted before work started.
- 2026-11-12: status rewritten; VS Code workflow set up. Owner's seven fixes done (above), built and self-tested; not committed.
- 2026-11-16 (cloud session): Linux build of the current branch verified (Ubuntu 24.04, Qt 6.4.2, ORT 1.17.3; UI and test-window
  snapshots under Xvfb look right). Linux/macOS viability and plan written: `LINUX-MACOS-PLAN.md`.
- 2026-11-17: fork tidied (`master` = clean upstream mirror, `trackhat-2026.1` default, remotes renamed). 2026.1 beta found to
  crash on Start (ONNX Runtime location, vJoy DLL mismatch); fixed. MediaPipe prototype built and tracking locally.
- 2026-11-18: head offset defaults -70 / -25 / 0 mm. Start sped up: the sensor was restarted twice by redundant frame size
  and FPS sets (DirectShow restarts on each, ~2 s); now only changed when different. Start 7.7 s -> ~4.3 s, UI self-test
  with tracking 14.4 s -> 10.3 s. The sensor opens at 640x480 MJPEG, ~58 fps by itself.
