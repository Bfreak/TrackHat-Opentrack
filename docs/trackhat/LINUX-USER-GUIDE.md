# TrackHat opentrack on Linux (2026.1 Beta 2, preview)

This is the first Linux build of TrackHat opentrack. It's the same app as the Windows Beta 2, with the setup
wizard, the 3D head preview and the test window, packaged as one AppImage file.

**It's a preview.** It has been built and checked on test machines without a camera. It hasn't been used with a
TrackHat sensor on Linux yet. Please tell us what works and what doesn't.

## Requirements
- A 64-bit PC (x86-64) and a desktop Linux from 2022 or later. Tested headless on Ubuntu 22.04 and 24.04,
  Debian 12, Fedora 41 and Arch.
- OpenGL 3.3, for the test window. Any graphics driver from the last ten years has it.
- An X11 or Wayland desktop. On Wayland the app runs through XWayland, so the center and pause hotkeys keep working.

## Install and start
1. Download `trackhat-opentrack-…-linux-x86_64.AppImage`.
2. Make it executable: right-click it, then Properties → Permissions → "Allow executing file as program". Or in a terminal:

       chmod +x trackhat-opentrack-*-linux-x86_64.AppImage

3. Double-click it, or run `./trackhat-opentrack-…-linux-x86_64.AppImage`.

If it says FUSE is missing (older Ubuntu: `sudo apt install libfuse2`), you can also start it without FUSE:

    ./trackhat-opentrack-…-linux-x86_64.AppImage --appimage-extract-and-run

Don't run it as root or with `sudo`: opentrack refuses to start as root.

Settings and profiles are saved in `~/.config/trackhat-v3`. Delete that folder to start again from the setup wizard.

## The sensor
Plug the TrackHat sensor in. The app should find it by itself and list it first, as "TrackHat sensor".

Your user must be able to open the camera. That's the default on desktop distros. If no camera is listed, add
yourself to the `video` group (`sudo usermod -aG video $USER`) and log in again.

The exposure presets (Near, Medium, Far) use first-guess values on Linux. If the picture is too dark or too bright,
please tell us which preset you used and how far you sit from the sensor. "Auto" works as on Windows.

## Games
In Options → Protocols every output runs at once, as on Windows. These are useful on Linux:

| Output | For |
|---|---|
| **Wine** (freetrack / TrackIR) | Windows games running under Wine or Steam Proton (DCS, IL-2, Elite Dangerous, Euro Truck Simulator 2…). Click **Settings** next to it and choose Proton and the game's Steam app ID, or your Wine prefix. |
| **X-Plane** | X-Plane 11 and 12 with the plugin (below). It reads the same data as the Wine output, so keep "Wine" ticked. |
| **UDP over network** | FlightGear and other programs that read opentrack UDP. |
| **libevdev joystick** | A virtual joystick for native Linux games. It's **off** by default, because games may treat it as a real controller. It needs write access to `/dev/uinput` (a udev rule, below). |

If an output says "Not available" (for example, Wine on a PC without Wine), it simply isn't used. The others still work.

### X-Plane plugin
Download `trackhat-opentrack-…-xplane-plugin-linux.zip` and unzip it into `X-Plane 12/Resources/plugins/`,
so you get `plugins/TrackHat/64/lin.xpl`. Start tracking in TrackHat opentrack before X-Plane.

### libevdev joystick: allow /dev/uinput
Create `/etc/udev/rules.d/60-trackhat-uinput.rules` containing:

    KERNEL=="uinput", SUBSYSTEM=="misc", TAG+="uaccess", OPTIONS+="static_node=uinput"

Then run `sudo udevadm control --reload && sudo udevadm trigger`, or restart.

## Not there on Linux
- Mouse emulation, vJoy, SimConnect and FSUIPC are Windows-only.
- The "Camera settings" button opens `qv4l2` if it's installed (`sudo apt install qv4l2`); otherwise it does nothing.
- The update check is shared with Windows: when it reports a new version, look for the Linux AppImage on the
  download page (it may come a little later than the Windows installer).

## Reporting problems
Tell us your distro and version, your desktop (GNOME, KDE…, and X11 or Wayland), and what happened. If the app
doesn't start, run it from a terminal and send us what it prints.
