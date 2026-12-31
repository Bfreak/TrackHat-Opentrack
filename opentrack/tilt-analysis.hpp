/* Trackhat: maths for the tilt recorder (opentrack/tilt-recorder.*), kept free of widgets so it can be
 * checked with synthetic data (OPENTRACK_TILT_RECORDER_SNAPSHOT).
 *
 * Input: the tracker's raw pose (before centering and mapping), cut into steps of a guided recording:
 * "hold still" and one sweep per rotation axis (yaw, pitch, roll), repeated in a few rounds.
 *
 * Output, per sweep axis and per other rotation axis: how much the other axis moves with it
 * (slope of a quadratic least-squares fit, so "pitch follows yaw by 6%"), how much that differs between
 * rounds, and how much of it is curve rather than straight line. A slope that is the same every round
 * comes from the sensor (tilt) or the neural net; one that changes from round to round is the person's own
 * movement, and no fixed correction can remove it. See docs/trackhat/TILT-RECORDER.md. */
#pragma once

#include <array>
#include <string>
#include <vector>

namespace tilt {

enum step_kind { still, sweep_yaw, sweep_pitch, sweep_roll, step_kind_count };

struct sample
{
    double t;                 // seconds since the recording started
    int round;                // 0-based
    step_kind step;
    double pose[6];           // raw: TX TY TZ (cm) yaw pitch roll (deg)
};

// The fit of one other axis against the swept axis, in one sweep: other = a + b * swept + c * swept^2.
struct fit
{
    double a = 0, b = 0, c = 0;
    double residual_rms = 0;  // what the fit doesn't explain: noise and the person's wobble
    bool ok = false;
};

struct sweep_result
{
    int round = 0;
    step_kind step = still;
    int n = 0;                // samples used
    double lo = 0, hi = 0;    // swept axis range (2nd and 98th percentile), deg
    bool enough = false;      // the range was wide enough to use
    std::array<fit, 6> fits;  // indexed by pose axis; the swept axis itself is left empty
};

struct still_result
{
    int round = 0;
    int n = 0;
    std::array<double, 6> mean {};
    std::array<double, 6> sd {};   // jitter while holding still (the tracker's noise plus the person's)
};

// One swept axis vs one other rotation axis, over all rounds.
struct coupling
{
    step_kind step = still;
    int other = 0;            // pose axis index (3..5)
    int rounds = 0;           // sweeps with enough range
    double slope = 0;         // mean b over the rounds (deg per deg)
    double slope_sd = 0;      // spread of b between rounds
    double angle_deg = 0;     // atan(slope): the sensor tilt that would cause it
    double edge_bend = 0;     // mean c * half-range^2: how far the other axis bends at the ends of the sweep, deg
    double edge_bend_sd = 0;
    double half_range = 0;    // mean half-range of the sweep, deg
    double residual = 0;      // mean residual rms, deg
    enum verdict_kind { too_little_data, negligible, varies, consistent } verdict = too_little_data;
};

struct report
{
    std::vector<still_result> stills;
    std::vector<sweep_result> sweeps;
    std::vector<coupling> couplings;           // (yaw, pitch, roll sweeps) x (the two other rotation axes)
    std::array<double, 6> noise {};            // mean jitter while still
    std::array<double, 6> center_spread {};    // spread of the "still" centers between rounds
    int rounds = 0;
    double duration = 0;
    double rate = 0;                           // samples per second actually received
};

// Thresholds (deg per deg). Below `negligible_slope` (about 1.7 deg of tilt) a correction isn't worth it.
constexpr double negligible_slope = .03;
// Wide enough sweeps, as max - min of the swept axis (deg).
constexpr double min_range[3] = { 25, 15, 12 };

const char* step_name(step_kind s);
const char* axis_name(int axis);
int swept_axis(step_kind s);                   // pose axis index of a sweep step

report analyse(const std::vector<sample>& samples);

// The report in plain words, most important first. level: 0 fine, 1 note, 2 a fixed correction would help.
struct finding { int level; std::string text; };
std::vector<finding> findings(const report& r);

std::string format_report(const report& r);   // plain text, for the saved .txt file
std::string to_csv(const std::vector<sample>& samples);

// Synthetic recording for checking the maths without a sensor: a head swept by a person with a little
// wobble, seen by a sensor rolled by `roll_tilt_deg` and pitched by `pitch_tilt_deg`, plus noise.
std::vector<sample> synthetic(int rounds, double roll_tilt_deg, double pitch_tilt_deg, double noise_deg,
                              double wobble, unsigned seed);

} // namespace tilt
