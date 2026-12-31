# USB power saving (selective suspend) and sensor freezes (2026-12-30)

Owner's report: Windows' **USB selective suspend** makes the TrackHat sensor freeze (it stops sending frames).
Beta 2 and earlier did nothing about it. From this change the Windows installer turns USB power saving off
**for the sensor only**; the rest of the PC's power settings are left alone.

## What it does
`installer/usb-power.ps1` (installed next to `opentrack.exe`, so it's in the portable zip too):
1. finds every device named `*TrackHat*` that Windows knows of, connected or not (Windows keeps one entry per USB
   port the sensor has been plugged into), and reads its USB `VID_xxxx&PID_xxxx` from it and its parent;
2. for every USB device node with that id (the composite device and its interfaces, on every port), sets in
   `HKLM\SYSTEM\CurrentControlSet\Enum\<instance>\Device Parameters`:
   `EnhancedPowerManagementEnabled`, `SelectiveSuspendEnabled`, `AllowIdleIrpInD3`, `DeviceSelectiveSuspended` = 0
   (DWORD), and unticks Device Manager's "Allow the computer to turn off this device to save power"
   (`root\wmi MSPower_DeviceEnable`, connected devices only);
3. restarts the connected sensor (`pnputil /restart-device`) so the values take effect; if that fails, unplug and
   replug it once.

The previous values are saved in `HKLM\SOFTWARE\TrackHat\UsbPower` (once per device, at its first change), and
`-Revert` puts them back, including Device Manager's checkbox (ticked again only if it was ticked before). Each
device node is changed (and reverted) on its own: if Windows refuses one, e.g. an old port's entry, the others are
still done. Log: `%ProgramData%\TrackHat\usb-power.log`. Exit codes: 0 done, 2 no sensor known to Windows yet,
3 not administrator, 4 some nodes refused (the rest done), 1 nothing could be changed / error.

## Installer
- Task **"Turn off USB power saving for the TrackHat sensor (recommended: stops freezes)"**, ticked by default.
  Runs the script with 64-bit PowerShell while installing (the installer is already elevated).
- Start menu: **"TrackHat sensor - USB power fix"**. It asks for administrator rights (UAC) and runs the script with a
  window that stays open. For a sensor plugged in for the first time after installing, or plugged into a new port.
- Uninstalling runs `-Revert`.
- Portable zip: right-click `usb-power.ps1` > Run with PowerShell (it asks for administrator rights with `-Elevate`,
  or run it from an administrator PowerShell).

## If freezes continue
Then the cause may be the hub or the PC-wide setting rather than the sensor's own node. Testers can try:
- Control Panel > Power Options > Change plan settings > Change advanced power settings > USB settings >
  USB selective suspend setting: **Disabled** (plugged in and battery);
- Device Manager > Universal Serial Bus controllers > each USB Root Hub / Generic USB Hub > Power Management:
  untick "Allow the computer to turn off this device to save power".

## Checked
- PowerShell parser: no errors (PowerShell 7.4 on Linux; CI also parses it on Windows).
- `installer/test-usb-power.ps1` (25 checks; run by Windows CI, also runs on Linux): the real script against a fake
  device list, registry and WMI, with a sensor remembered on two ports (the old port refuses changes), a value set
  before TrackHat, and a webcam. Apply sets all 4 values on the sensor's other nodes, unticks its checkbox, leaves
  the refused port and the webcam alone (exit 4); applying again keeps the original backup; revert restores the
  earlier value, removes the added ones, re-ticks the checkbox and removes the backups; no sensor: exit 2.
- Windows CI (`Check usb-power.ps1` step): installed into `build/install`, parses, the test above passes, `-DryRun` with no sensor exits 2,
  `-DryRun` against a USB device on the runner (if it has one) exits 0. Inno Setup compiles the installer.

## Not checked yet
- **Never run on a real PC with the sensor** (no Windows here): whether the values are written (Administrators
  normally may write `Device Parameters`), whether `pnputil /restart-device` works for the sensor, and **whether it
  actually stops the freezes**. First test: install on the owner's PC, look at the log, then use the sensor for a
  long session.
- Linux: not handled. The kernel's USB autosuspend normally leaves a streaming UVC camera alone; if Linux testers
  see freezes, `usbcore.autosuspend=-1` or a udev rule for the sensor's id would be the equivalent.
