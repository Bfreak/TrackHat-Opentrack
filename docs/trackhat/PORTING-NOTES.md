# TrackHat fork of OpenTrack: porting notes

Branch `main` (was `trackhat-2026.1`) = **OpenTrack 2026.1.0** + the TrackHat v3 ("sensor v2") feature set
+ a curated set of upstream fixes made after the 2026.1.0 release.

## Where the TrackHat features came from

Upstream `opentrack/opentrack` holds three generations of TrackHat work:

| Generation | Refs | Notes |
|---|---|---|
| Clip & cap (2015-18) | branch `trackhat` | PS3 Eye + point tracker, wizard UI. Not ported. |
| Sensor v1 (2021-22) | `trackhat-camera`, tags `trackhat-opentrack-2.2/2.2b` | `tracker-trackhat`, already upstream. Not ported separately. |
| **Sensor v2 / v3 (2023-24)** | `trackhat-sensor-v2`, tags `trackhat-opentrack-3.1/3.2` | **This is what was ported.** |

The branch was merged (real 3-way merge, history preserved) into the 2026.1.0 release tag.

## Feature set carried over

- Compact UI, TrackHat branding/assets/icons, 320x240 preview, window title, 30 Hz UI refresh
  (`opentrack/defs.hpp` `UI_*` switches, `main-window.*`, `pose-widget`)
- TrackHat-only build: neural-net tracker + accela filter are forced and their selectors hidden
  (`cmake/opentrack-variant.cmake` is where the module list now lives; upstream removed `variant/`)
- Neural-net tracker: fixed 60 degree lens FOV, fixed 640x480@60 MJPEG capture, "TrackHat sensor"
  camera preferred (any other camera selectable by name), exposure presets
  (Near/Medium/Far/Custom), "Camera settings" only enabled for Custom, advanced options hidden
- `video-opencv`: exposure presets + camera property set, device path not appended to DShow names
- Software-update checker against trackhat.org (ported from `QRegExp` to `QRegularExpression`)
- OSC output (needs `-DSDK_OSCPACK=<path>`; identical to upstream)
- Installer script changes
- Output goes to every enabled protocol at once (`logic/multi-protocol.*`, Options > Protocols); upstream sends to one
  chosen protocol. Mouse emulation is off by default and warns when enabled.
- Midnight theme, mannequin-head pose preview with crosshair and reticle, "tracking stopped" in Kinishinai NBP.
- Neuralnet tracker reopens the camera when Camera override changes while tracking; the sensor is the list's default
  entry ("Default (first camera)" without it). Exposure preset Auto (`exposure_preset::automatic` = 4, the default).
  Fixed window title "TrackHat Opentrack"; Profile box title notes that tracking must stop to change profile.
- Head-tracking test window (`head-test/`, new in the 2026.1 port): 3D cockpit / race car / soldier scenes
  driven by the mapped pose, opened from the main window. See `docs/trackhat/HEAD-TEST.md`.
- Windows: USB selective suspend turned off for the sensor only (`installer/usb-power.ps1`, installer task,
  Start-menu "USB power fix", reverted on uninstall). See `docs/trackhat/USB-POWER.md`.
- Tilt recorder (`opentrack/tilt-recorder.*`, `opentrack/tilt-analysis.*`, new in 2026.1, Options > Tilt
  recorder...): a guided recording of the raw pose that measures axis cross-coupling and its repeatability.
  Changes no settings. See `docs/trackhat/TILT-RECORDER.md`.
- CI: `.github/workflows/trackhat-windows.yml` (MSVC build, installer, portable zip); upstream's
  `cmake.yml` made manual-only

## Deliberate differences from the 2023-24 TrackHat code

- **Neural-net model**: default is now upstream `head-pose-0.5-small.onnx` (was 0.2-small).
  `head-pose-0.2-small.onnx` is still installed so existing profiles keep working.
- **Roll computation, "no pose before first detection", model picker, FPS/resolution code** are now
  upstream's implementations (upstream fixed roll in 2023 and 2025; `tracking_valid_` supersedes
  TrackHat's `optional<Affine>` workaround). The model picker UI is not exposed.
- **Defaults kept at TrackHat's values** where upstream changed them for tuning reasons:
  ONNX threads 1 (upstream now 2). Head center offset is TrackHat's own: forward -70 mm, up -25 mm, right 0
  (2026-11-18; was 200 / 0 / 0, upstream -100 / 0 / 0).
- `exposure_preset` enumerators renamed `range_near/range_far/range_medium` (the old `near`/`far`
  names are macros in `<windows.h>`). Numeric values are unchanged, so saved profiles stay valid.
- ps3eye submodule and MSVC `sdk-paths-*` files use upstream's versions (not used by the TrackHat build).
- `todo.md` and the personal todo commits were not carried over.
- **Default X and roll invert (2026-11-19)**: `spline/axis-opts.cpp` defaults `x-invert-sign` and
  `roll-invert-sign` to true; with the TrackHat sensor both moved the wrong way in the owner's tests (the tracker maps
  image right to +X, as upstream does; old Trackhat 3.2 profiles had `roll-invert-sign-post`).
- **"starting..." and camera opening off the UI thread (2026-11-19)**: `api/plugin-api.hpp` gains
  `ITracker::is_starting()` (default false). `tracker-neuralnet` no longer opens the camera in `start_tracker()`
  (only checks one exists) but in `run()`, and reports starting until a frame comes without the start-up exposure
  wait. `main-window.cpp` / `pose-widget` show the `state_starting` banner meanwhile. Upstream blocks the UI.
- **Accela defaults (2026-11-19)**: smoothing 2.15 deg / 1.3 mm, deadzone 0.17 deg / 0.85 mm
  (`filter-accela/accela-settings.hpp`; upstream 1.5 / 1.0 / 0.03 / 0.1).
- **First-run setup wizard (2026-11-18)**: Trackhat-only, `opentrack/setup-wizard.*` and `gui/key-capture.*`;
  Options gets a "Setup wizard..." button. Details in `SETUP-WIZARD.md`.
- **Windows runtime DLLs (2026-11-17)**: the 2026.1 beta crashed on Start.
  - `onnxruntime.dll` is installed into `modules\` (`tracker-neuralnet/CMakeLists.txt`); `env.cpp` loads it from
    there and upstream installed it next to the exe.
  - `vJoyInterface.dll` is no longer shipped with MSVC builds: `proto-vjoystick` delay-loads it and loads the copy
    that the installed vJoy driver put in `Program Files\vJoy\x64` (path from the vJoy uninstall registry key). The
    SDK copy from opentrack-depends corrupted the heap with driver 2.1.9.1. MinGW builds still link and ship it.
- **Linux (2026-12-08, branch `trackhat-linux`)**, see `LINUX-BUILD.md`:
  - `compat/camera-names.cpp` lists only V4L2 nodes with `V4L2_CAP_VIDEO_CAPTURE` (UVC metadata nodes made each
    camera appear twice) and turns a "Name: Name" card string into "Name", so the sensor matches "TrackHat sensor".
  - `video-opencv/impl-camera.cpp`: on Linux, Near/Medium/Far set manual exposure (`CAP_PROP_AUTO_EXPOSURE` 1) and
    then 156 / 312 / 625 (100 us units), the equivalents of DirectShow's -6/-5/-4. Not calibrated on the sensor.
  - `logic/multi-protocol.cpp`: the libevdev virtual joystick is off by default, like mouse emulation.
  - AppImage packaging and CI in `scripts/linux/` and `.github/workflows/trackhat-linux.yml`.
- Version string comes from `trackhat-opentrack-*` tags (`cmake/opentrack-version.cmake`), and the update check
  compares version numbers (only newer releases are offered) instead of exact strings. Since 2026.1-beta2,
  pre-releases of the same version are ordered too: alpha < beta < rc, then by number ("-beta" = 1), so the site
  can announce e.g. beta3 to beta2 users. (Beta 1 builds still treat all 2026.1 pre-releases as equal.)

## Upstream fixes after 2026.1.0 that were cherry-picked

Linux/macOS NN build: `f93040e6 9fc56ac8 8497be40 0779d3ce 4efe501b`
Camera: `6e733b5b dfe82d8f` (MJPEG ordering, incl. the Windows-specific variant)
Tracker: `03a0e69b 3adbb90f` (new models), `a9a60fb2` (robustness), `fd8f1039` (auto-centering,
reports lost tracking), `99815e8a` (ONNX thread-pool spinning), `dede44d3`, `13130d1b` (partial)
Core: `095112e3 570ab7af 0dcdded3(partial) 93693018 8c42983c bae736f6 7eb4ab61 095a65a3`

Not taken: DBus interface, Linux V4L2 ioctl workaround, OpenCV 5 build fixes, translations,
other trackers, `accela-hamilton` as default filter.

## Build (Linux, verified)

    sudo apt install ninja-build libproc2-dev libopencv-dev qt6-tools-dev qt6-l10n-tools \
        qt6-serialport-dev qt6-base-private-dev qt6-multimedia-dev libusb-1.0-0-dev \
        libsdl2-dev libevdev-dev liboscpack-dev
    # ONNX Runtime 1.17.3: https://github.com/microsoft/onnxruntime/releases (linux-x64 tgz)
    cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DONNXRuntime_DIR=<ort dir> -DSDK_OSCPACK=/usr \
        -S . -B ../build && ninja -C ../build install

OpenTrack refuses to run as root.

## Not verified

- **Windows build/installer**: compiled with MSVC and packaged by CI (`.github/workflows/trackhat-windows.yml`),
  but not yet run on real Windows. The DirectShow code path in
  `compat/camera-names.cpp` was edited by hand.
- Real camera capture, exposure presets on a real TrackHat sensor, and tracking quality of the
  0.5-small model have not been tested (no camera in the test environment).
