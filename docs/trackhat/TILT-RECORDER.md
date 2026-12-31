# Tilt recorder (2026-12-17)

The measurement step before any "sweep correction" tool. It answers one question with data:
**when someone moves their head on one axis, do the other axes move with it by the same amount every time?**
If yes, that comes from the sensor (tilted on the monitor) or the neural net, and a fixed correction can remove
it. If it changes from round to round, it is the person's own movement, and a fixed correction would make
things worse as often as better.

Nothing in the profile is changed. It only records and reports.

## Using it
Options > **Tilt recorder...** (next to "Setup wizard..."). Starts tracking if needed and stops it again afterwards.

One round = hold still 5 s, turn left/right 12 s, nod up/down 12 s, tilt side to side 12 s, each with a 3 s
"get ready". 3 rounds, about 2.5 minutes. A dot (a tilting line for roll) paces the movement at one cycle per
6 s. **The live tracking reading is hidden while recording**, so the person can't steer by it and distort what
is being measured. A warning shows if the sensor loses the face for more than 1.5 s.

Files, per recording, in `<settings folder>/tilt-recordings/` (`~/.config/trackhat-v3` on Linux,
`Documents\trackhat-v3` on Windows; `ini\` next to the exe for a portable install):
- `tilt-YYYYMMDD-HHMMSS.csv`: every new tracker frame: `t, round, step, x_cm, y_cm, z_cm, yaw_deg, pitch_deg, roll_deg`
  (the raw pose: before centering, mapping curves, filter and inversions).
- `tilt-YYYYMMDD-HHMMSS.txt`: the report (summary in words, then the tables).

Testers can send both files; the .csv is enough to redo the analysis.

## What it computes (`opentrack/tilt-analysis.cpp`)
For each sweep (yaw, pitch, roll) and each of the two other rotation axes:
`other = a + b * (swept - mean) + c * (swept - mean)^2`, least squares, refitted once without points more than
4 rms away (a dropped frame, a sneeze). Then, over the rounds:
- **slope** `b`: "pitch moves along +9% of yaw". `atan(b)` is the sensor tilt that would cause it
  (a sensor rolled by θ gives a yaw-sweep pitch slope of tan θ and a pitch-sweep yaw slope of -tan θ).
- **spread** of `b` between rounds: the person's own repeatability.
- **bend at the edges** `c * half_range^2`: how far the other axis curves away at the ends of the sweep. This is
  the part a straight correction can't remove (stage 2: a capped curve).
- holding still: jitter (sd) per axis, and how far "center" moves between rounds.

Verdict per pair: fewer than 2 usable sweeps: too little data. |slope| < 0.03 (about 1.7°): negligible.
Spread × 2 > |slope|: **varies** (person). Otherwise **consistent** (worth correcting). A bend is reported when
it is at least 1.5° and its spread × 2 is smaller than it. Sweeps narrower than 25° yaw / 15° pitch / 12° roll
(2nd to 98th percentile) are not used.

## Checked
- Synthetic recordings (`tilt::synthetic`): sensor roll 5° / pitch 3° comes out as 5.3° / 3.1°; −8° / 6° as
  −7.6° / 6.1°; a level sensor gives "negligible"; a person who moves differently every round (wobble 0.1) gives
  "varies", not a false tilt. The built-in −0.004·yaw² pitch arc is reported as a −4.9° bend at ±35°, as
  expected.
- `OPENTRACK_TILT_RECORDER_LIVE_TEST=<dir>` (Linux, Xvfb): a whole 2.5 min recording through the real recording
  loop, with a simulated head instead of the tracker (60 fps, sensor rolled 5°): 60 samples/s recorded, tilt
  reported as 5.0°, bend −3.1° (simulated −3.07°).
- `OPENTRACK_TILT_RECORDER_SNAPSHOT=<dir>`: all pages and two synthetic results as PNGs (also in the Linux CI
  smoke test and the VS Code task "Tilt recorder screenshots").

## Not checked yet
- **Never run with the sensor.** Real numbers (jitter, typical tilt, how repeatable people are) are unknown; the
  thresholds above are first guesses to be tuned once there are a few real recordings.
- The neural net may couple axes by itself (not only the sensor's tilt); the recorder can't tell those apart,
  but either way a consistent coupling is what a correction could remove.
- Windows: not run (no Windows here); the CI build compiles it.

## Next (if the recordings show consistent couplings)
1. Collect recordings from the owner and a few testers, the sensor deliberately level and deliberately tilted.
2. If the slopes are consistent and larger than people's spread: stage 1, a fixed tilt correction (a rotation of
   the raw pose), estimated from these sweeps; stage 2 only if the bends are consistent too.
3. Possibly an optional setup-wizard step after "head center".
