# Linux build

## Release build: CI AppImage (from 2026-12-08)
`.github/workflows/trackhat-linux.yml` ("Trackhat Linux (AppImage)") runs on every push to `main` and work branches (and release tags),
next to the Windows workflow (about 8 minutes for the build, plus 4 minutes for the distro tests). It:

1. builds on **Ubuntu 22.04** (glibc 2.35, so the result runs on 2022+ distros) with Qt 6.8.3 (same as Windows,
   `install-qt-action`), a static minimal OpenCV 4.10 (V4L2, bundled libjpeg; cached), ONNX Runtime 1.17.3,
   distro oscpack and libevdev, `wine64-tools` for the Wine/Proton wrapper (64-bit, `-m64`), and the X-Plane SDK
   when its download works;
2. uses `scripts/linux/trackhat-linux.cmake` (`-DOPENTRACK_USERCONFIG=…`) instead of upstream's
   `sdk-paths-runner@GNU-Linux.cmake` (which GitHub's `runner` user would otherwise load: `-O0`, debug).
   Flags `-O2 -march=x86-64-v2 -mtune=generic`, never `-march=native`;
3. installs with prefix `/usr` into `AppDir/` and runs `scripts/linux/make-appimage.sh`:
   - `linuxdeploy` + `linuxdeploy-plugin-qt` collect the libraries;
   - the install layout is kept (`usr/bin/opentrack`, modules, models and test-window assets in
     `usr/libexec/opentrack`); rpaths are set with `patchelf`;
   - libstdc++ and libgcc_s are left to the system;
   - `libOpenGL.so.0` is shipped in `usr/lib/fallback`, which AppRun uses only when the system has none
     (`scripts/linux/apprun-hook.sh`; the hook also defaults `QT_QPA_PLATFORM=xcb` for the X11 hotkeys);
   - `appimagetool` writes the file;
4. tests headless with `scripts/linux/smoke-test.sh` (Xvfb, software OpenGL): `OPENTRACK_UI_SNAPSHOT`,
   `OPENTRACK_SETUP_WIZARD_SNAPSHOT` and `OPENTRACK_HEAD_TEST_SNAPSHOT` must each exit 0 with their PNGs, and a
   normal start must still be running after 15 s. It runs on the build machine and, through
   `scripts/linux/container-test.sh`, in clean **Ubuntu 24.04, Debian 12, Fedora 41 and Arch** containers;
5. uploads `<version>-linux-x86_64.AppImage`, `<version>-xplane-plugin-linux.zip` (`TrackHat/64/lin.xpl`) and the
   screenshots per distro. Run it manually with `release_tag` to attach the files to a GitHub release.

The build log's "system libraries needed" list is what the AppImage expects from the system (X11/xcb, GL/EGL,
fontconfig, glibc...).

Users: `docs/trackhat/LINUX-USER-GUIDE.md`.

## Local build (any distro)

    sudo apt install ninja-build libproc2-dev libopencv-dev qt6-tools-dev qt6-l10n-tools \
        qt6-serialport-dev qt6-base-private-dev qt6-multimedia-dev libusb-1.0-0-dev \
        libsdl2-dev libevdev-dev liboscpack-dev
    # ONNX Runtime 1.17.3 linux-x64 tgz from https://github.com/microsoft/onnxruntime/releases -> $ORT
    cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DONNXRuntime_DIR=$ORT -DSDK_OSCPACK=/usr -S . -B ../build
    ninja -C ../build install        # configure with -DCMAKE_INSTALL_PREFIX=... to choose the install dir

Ubuntu 22.04 has `libprocps-dev` instead of `libproc2-dev`; both work. Run as a **non-root** user. Headless GUI
smoke test:

    Xvfb :99 -screen 0 1280x800x24 &
    DISPLAY=:99 <install>/bin/opentrack      # screenshot with `import -window root shot.png`

Verified 2026-11-16 on Ubuntu 24.04 (Qt 6.4.2). Default flags use `-march=native`: fine locally, not for distribution.
Release-build gotcha already fixed on the branch: `env.cpp` QFunctionPointer->void* error (upstream fix `f93040e6` and friends).

## Not verified on Linux
- Anything with a real camera or the TrackHat sensor: the sensor's V4L2 name, 640x480@60 MJPEG capture, the
  exposure values for Near/Medium/Far, tracking speed.
- The Wine/Proton output with a real game, the X-Plane plugin in X-Plane, the libevdev joystick.
- Real desktops (GNOME/KDE, X11/Wayland, real GPU drivers): the tests use Xvfb and Mesa's software renderer.
