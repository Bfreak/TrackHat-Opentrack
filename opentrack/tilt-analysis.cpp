#include "tilt-analysis.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <random>
#include <sstream>

namespace tilt {

static constexpr double pi = 3.14159265358979323846;
static constexpr double still_settle = 1.0;    // s: ignore the start of a "hold still" step

const char* step_name(step_kind s)
{
    switch (s)
    {
    case still: return "still";
    case sweep_yaw: return "yaw";
    case sweep_pitch: return "pitch";
    case sweep_roll: return "roll";
    default: return "?";
    }
}

const char* axis_name(int axis)
{
    static const char* const names[6] = { "X", "Y", "Z", "yaw", "pitch", "roll" };
    return axis >= 0 && axis < 6 ? names[axis] : "?";
}

int swept_axis(step_kind s)
{
    switch (s)
    {
    case sweep_yaw: return 3;
    case sweep_pitch: return 4;
    case sweep_roll: return 5;
    default: return -1;
    }
}

static double mean(const std::vector<double>& v)
{
    return v.empty() ? 0 : std::accumulate(v.begin(), v.end(), 0.) / (double)v.size();
}

static double sd(const std::vector<double>& v)
{
    if (v.size() < 2)
        return 0;
    const double m = mean(v);
    double s = 0;
    for (double x : v)
        s += (x - m) * (x - m);
    return std::sqrt(s / double(v.size() - 1));
}

static double percentile(std::vector<double> v, double q)
{
    if (v.empty())
        return 0;
    std::sort(v.begin(), v.end());
    const double pos = q * double(v.size() - 1);
    const size_t i = (size_t)pos;
    const double f = pos - (double)i;
    return i + 1 < v.size() ? v[i] * (1 - f) + v[i + 1] * f : v[i];
}

// y = a + b x' + c x'^2 with x' = x - x0, least squares; x0 = mean of x. Returns false if singular.
static bool quad_fit(const std::vector<double>& x, const std::vector<double>& y, const std::vector<char>& use,
                     double x0, fit& out)
{
    double S[5] {}, T[3] {};
    int n = 0;
    for (size_t i = 0; i < x.size(); i++)
    {
        if (!use[i])
            continue;
        const double u = x[i] - x0;
        double p = 1;
        for (int k = 0; k < 5; k++) { S[k] += p; p *= u; }
        T[0] += y[i]; T[1] += y[i] * u; T[2] += y[i] * u * u;
        n++;
    }
    if (n < 10)
        return false;
    // normal equations [S0 S1 S2; S1 S2 S3; S2 S3 S4] [a b c] = T, Cramer's rule
    const double m[3][3] = { { S[0], S[1], S[2] }, { S[1], S[2], S[3] }, { S[2], S[3], S[4] } };
    auto det3 = [](const double a[3][3]) {
        return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
             - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
             + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    };
    const double d = det3(m);
    if (!std::isfinite(d) || std::fabs(d) < 1e-9 * std::max(1., S[0] * S[2] * S[4]))
        return false;
    double r[3];
    for (int k = 0; k < 3; k++)
    {
        double mk[3][3];
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                mk[i][j] = j == k ? T[i] : m[i][j];
        r[k] = det3(mk) / d;
    }
    out.a = r[0]; out.b = r[1]; out.c = r[2];
    double ss = 0;
    for (size_t i = 0; i < x.size(); i++)
        if (use[i])
        {
            const double u = x[i] - x0, e = y[i] - (out.a + out.b * u + out.c * u * u);
            ss += e * e;
        }
    out.residual_rms = std::sqrt(ss / n);
    out.ok = true;
    return true;
}

// fit, then once more without the points more than 4 rms away (a lost frame, a sneeze)
static fit robust_fit(const std::vector<double>& x, const std::vector<double>& y, double x0)
{
    std::vector<char> use(x.size(), 1);
    fit f;
    if (!quad_fit(x, y, use, x0, f))
        return f;
    const double lim = 4 * std::max(f.residual_rms, 1e-6);
    int dropped = 0;
    for (size_t i = 0; i < x.size(); i++)
    {
        const double u = x[i] - x0;
        if (std::fabs(y[i] - (f.a + f.b * u + f.c * u * u)) > lim)
            use[i] = 0, dropped++;
    }
    if (dropped)
    {
        fit g;
        if (quad_fit(x, y, use, x0, g))
            f = g;
    }
    return f;
}

report analyse(const std::vector<sample>& samples)
{
    report r;
    if (samples.empty())
        return r;
    r.duration = samples.back().t - samples.front().t;
    for (const sample& s : samples)
        r.rounds = std::max(r.rounds, s.round + 1);

    // group: (round, step) -> samples, in order
    struct group { int round; step_kind step; std::vector<const sample*> v; };
    std::vector<group> groups;
    for (const sample& s : samples)
    {
        if (groups.empty() || groups.back().round != s.round || groups.back().step != s.step)
            groups.push_back({ s.round, s.step, {} });
        groups.back().v.push_back(&s);
    }
    double recorded = 0;
    size_t count = 0;
    for (const group& g : groups)
        if (g.v.size() > 1)
            recorded += g.v.back()->t - g.v.front()->t, count += g.v.size();
    r.rate = recorded > 0 ? double(count) / recorded : 0;

    for (const group& g : groups)
    {
        if (g.step == still)
        {
            still_result st;
            st.round = g.round;
            const double t0 = g.v.front()->t;
            std::array<std::vector<double>, 6> vals;
            for (const sample* s : g.v)
                if (s->t - t0 >= still_settle)
                    for (int a = 0; a < 6; a++)
                        vals[a].push_back(s->pose[a]);
            st.n = (int)vals[0].size();
            if (st.n < 5)
                continue;
            for (int a = 0; a < 6; a++)
                st.mean[a] = mean(vals[a]), st.sd[a] = sd(vals[a]);
            r.stills.push_back(st);
            continue;
        }
        const int p = swept_axis(g.step);
        if (p < 0)
            continue;
        sweep_result sw;
        sw.round = g.round;
        sw.step = g.step;
        sw.n = (int)g.v.size();
        std::vector<double> x;
        for (const sample* s : g.v)
            x.push_back(s->pose[p]);
        sw.lo = percentile(x, .02);
        sw.hi = percentile(x, .98);
        sw.enough = sw.hi - sw.lo >= min_range[p - 3] && sw.n >= 30;
        const double x0 = mean(x);
        for (int a = 0; a < 6; a++)
        {
            if (a == p)
                continue;
            std::vector<double> y;
            for (const sample* s : g.v)
                y.push_back(s->pose[a]);
            sw.fits[a] = robust_fit(x, y, x0);
        }
        r.sweeps.push_back(sw);
    }

    for (int a = 0; a < 6; a++)
    {
        std::vector<double> sds, means;
        for (const still_result& st : r.stills)
            sds.push_back(st.sd[a]), means.push_back(st.mean[a]);
        r.noise[a] = mean(sds);
        r.center_spread[a] = sd(means);
    }

    for (step_kind k : { sweep_yaw, sweep_pitch, sweep_roll })
    {
        const int p = swept_axis(k);
        for (int o = 3; o < 6; o++)
        {
            if (o == p)
                continue;
            coupling c;
            c.step = k;
            c.other = o;
            std::vector<double> b, bend, half, res;
            for (const sweep_result& sw : r.sweeps)
            {
                if (sw.step != k || !sw.enough || !sw.fits[o].ok)
                    continue;
                const double h = (sw.hi - sw.lo) / 2;
                b.push_back(sw.fits[o].b);
                bend.push_back(sw.fits[o].c * h * h);
                half.push_back(h);
                res.push_back(sw.fits[o].residual_rms);
            }
            c.rounds = (int)b.size();
            c.slope = mean(b);
            c.slope_sd = sd(b);
            c.angle_deg = std::atan(c.slope) * 180 / pi;
            c.edge_bend = mean(bend);
            c.edge_bend_sd = sd(bend);
            c.half_range = mean(half);
            c.residual = mean(res);
            if (c.rounds < 2)
                c.verdict = coupling::too_little_data;
            else if (std::fabs(c.slope) < negligible_slope)
                c.verdict = coupling::negligible;
            else if (2 * c.slope_sd > std::fabs(c.slope))
                c.verdict = coupling::varies;
            else
                c.verdict = coupling::consistent;
            r.couplings.push_back(c);
        }
    }
    return r;
}

static std::string fmt(const char* f, double a, double b = 0, double c = 0, double d = 0)
{
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, a, b, c, d);
    return buf;
}

static bool bend_matters(const coupling& c)
{
    return c.rounds >= 2 && std::fabs(c.edge_bend) >= 1.5 && 2 * c.edge_bend_sd < std::fabs(c.edge_bend);
}

std::vector<finding> findings(const report& r)
{
    std::vector<finding> ret;
    if (r.sweeps.empty())
    {
        ret.push_back({ 1, "Nothing was recorded. Is the sensor tracking your face?" });
        return ret;
    }
    int short_sweeps = 0;
    for (const sweep_result& sw : r.sweeps)
        short_sweeps += !sw.enough;
    if (short_sweeps)
        ret.push_back({ 1, fmt("%.0f of the sweeps were too small to use (turn further next time: at least %.0f deg "
                               "of yaw, %.0f deg of pitch, %.0f deg of roll from one side to the other).",
                               short_sweeps, min_range[0], min_range[1], min_range[2]) });

    int consistent = 0;
    for (const coupling& c : r.couplings)
    {
        const std::string what = std::string("When you ") +
            (c.step == sweep_yaw ? "turn (yaw)" : c.step == sweep_pitch ? "nod (pitch)" : "tilt (roll)") +
            ", " + axis_name(c.other);
        switch (c.verdict)
        {
        case coupling::too_little_data:
            ret.push_back({ 1, what + ": not enough good sweeps to tell." });
            break;
        case coupling::negligible:
            break;
        case coupling::varies:
            ret.push_back({ 1, what + fmt(" moves along %+.0f%% on average, but it changes from round to round "
                                         "(spread %.0f%%). That is your own movement, not the sensor: a fixed "
                                         "correction would not help.", c.slope * 100, c.slope_sd * 100) });
            break;
        case coupling::consistent:
            consistent++;
            ret.push_back({ 2, what + fmt(" moves along %+.0f%% (same in every round, spread %.0f%%). "
                                         "That is what a sensor tilted by about %.1f deg would do: a fixed "
                                         "correction would help.", c.slope * 100, c.slope_sd * 100, c.angle_deg) });
            break;
        }
        if (bend_matters(c))
            ret.push_back({ 2, what + fmt(" also bends by %+.1f deg at the ends of the sweep (+-%.0f deg), the same "
                                         "every round: a curve correction (stage 2) could remove it.",
                                         c.edge_bend, c.half_range) });
    }
    if (!consistent)
        ret.insert(ret.begin(), { 0, "No axis follows another by the same amount every round: the sensor's tilt "
                                     "is too small to matter, or smaller than your own variation." });

    if (r.stills.size() >= 2)
        ret.push_back({ 1, fmt("Holding still, the reading jitters by %.2f deg yaw, %.2f deg pitch, %.2f deg roll. ",
                               r.noise[3], r.noise[4], r.noise[5]) +
                           fmt("Your center changed by %.1f deg yaw, %.1f deg pitch, %.1f deg roll between rounds.",
                               r.center_spread[3], r.center_spread[4], r.center_spread[5]) });
    return ret;
}

std::string format_report(const report& r)
{
    std::ostringstream o;
    o << "TrackHat tilt recording\n";
    o << fmt("rounds %.0f, %.0f s, %.0f samples/s\n\n", r.rounds, r.duration, r.rate);
    o << "Summary\n";
    for (const finding& f : findings(r))
        o << (f.level == 2 ? "  ! " : "  - ") << f.text << "\n";

    o << "\nCouplings (slope = other axis deg per swept axis deg; mean over the rounds)\n";
    o << "  sweep  other  rounds   slope    sd   tilt(deg)  bend@edge(deg)  sd   half-range  resid  verdict\n";
    static const char* const verdicts[] = { "too little data", "negligible", "varies (person)", "CONSISTENT" };
    for (const coupling& c : r.couplings)
    {
        char buf[256];
        std::snprintf(buf, sizeof(buf), "  %-6s %-6s %4d  %+7.3f %6.3f  %+7.2f   %+9.2f  %6.2f  %7.1f  %6.2f  %s\n",
                      step_name(c.step), axis_name(c.other), c.rounds, c.slope, c.slope_sd, c.angle_deg,
                      c.edge_bend, c.edge_bend_sd, c.half_range, c.residual, verdicts[c.verdict]);
        o << buf;
    }

    o << "\nSweeps\n";
    o << "  round sweep   n    range(deg)       ok   yaw b/c        pitch b/c      roll b/c       X b(cm/deg) Y b  Z b\n";
    for (const sweep_result& sw : r.sweeps)
    {
        char buf[320];
        auto bc = [&](int a) {
            if (a == swept_axis(sw.step))
                return std::string("      -       ");
            char t[40];
            std::snprintf(t, sizeof(t), "%+.3f/%+.4f", sw.fits[a].b, sw.fits[a].c);
            return std::string(t);
        };
        std::snprintf(buf, sizeof(buf), "  %3d   %-6s %4d  %+6.1f..%+6.1f   %-3s  %-14s %-14s %-14s %+.3f %+.3f %+.3f\n",
                      sw.round + 1, step_name(sw.step), sw.n, sw.lo, sw.hi, sw.enough ? "yes" : "no",
                      bc(3).c_str(), bc(4).c_str(), bc(5).c_str(), sw.fits[0].b, sw.fits[1].b, sw.fits[2].b);
        o << buf;
    }

    o << "\nHolding still (mean / jitter sd)\n";
    o << "  round    n   X        Y        Z        yaw      pitch    roll\n";
    for (const still_result& st : r.stills)
    {
        char buf[320];
        std::snprintf(buf, sizeof(buf), "  %3d  %5d", st.round + 1, st.n);
        o << buf;
        for (int a = 0; a < 6; a++)
        {
            std::snprintf(buf, sizeof(buf), "  %+6.1f/%.2f", st.mean[a], st.sd[a]);
            o << buf;
        }
        o << "\n";
    }
    return o.str();
}

std::string to_csv(const std::vector<sample>& samples)
{
    std::ostringstream o;
    o << "t,round,step,x_cm,y_cm,z_cm,yaw_deg,pitch_deg,roll_deg\n";
    char buf[256];
    for (const sample& s : samples)
    {
        std::snprintf(buf, sizeof(buf), "%.4f,%d,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n", s.t, s.round + 1,
                      step_name(s.step), s.pose[0], s.pose[1], s.pose[2], s.pose[3], s.pose[4], s.pose[5]);
        o << buf;
    }
    return o.str();
}

std::vector<sample> synthetic(int rounds, double roll_tilt_deg, double pitch_tilt_deg, double noise_deg,
                              double wobble, unsigned seed)
{
    std::mt19937 rng(seed);
    std::normal_distribution<double> n01(0, 1);
    const double rt = roll_tilt_deg * pi / 180, pt = pitch_tilt_deg * pi / 180;
    std::vector<sample> out;
    double t = 0;
    const double dt = 1. / 60;
    struct st { step_kind k; double len, amp; };
    const st steps[] = { { still, 4, 0 }, { sweep_yaw, 12, 35 }, { sweep_pitch, 12, 20 }, { sweep_roll, 10, 18 } };
    for (int r = 0; r < rounds; r++)
    {
        // the person's habits this round: how much they nod while turning etc., and where "center" is
        const double k_py = wobble * n01(rng), k_ry = wobble * n01(rng), k_yp = wobble * n01(rng);
        const double k_rp = wobble * n01(rng), k_yr = wobble * n01(rng), k_pr = wobble * n01(rng);
        const double cy = 1.5 * n01(rng), cp = 1.5 * n01(rng), cr = .8 * n01(rng);
        for (const st& s : steps)
        {
            t += 2;   // "get ready" pause, not recorded
            for (double u = 0; u < s.len; u += dt)
            {
                const double w = s.amp * std::sin(2 * pi * u / 6);
                double yaw = cy, pitch = cp, roll = cr;
                switch (s.k)
                {
                case sweep_yaw:   yaw += w; pitch += k_py * w - .004 * w * w; roll += k_ry * w; break;
                case sweep_pitch: pitch += w; yaw += k_yp * w; roll += k_rp * w; break;
                case sweep_roll:  roll += w; yaw += k_yr * w; pitch += k_pr * w; break;
                default: break;
                }
                // the sensor: rolled by rt mixes yaw into pitch, pitched by pt mixes yaw into roll
                const double y1 = std::cos(rt) * yaw - std::sin(rt) * pitch;
                const double p1 = std::sin(rt) * yaw + std::cos(rt) * pitch;
                const double y2 = std::cos(pt) * y1 - std::sin(pt) * roll;
                const double r2 = std::sin(pt) * y1 + std::cos(pt) * roll;
                sample smp;
                smp.t = t;
                smp.round = r;
                smp.step = s.k;
                smp.pose[0] = .1 * yaw + .2 * n01(rng);
                smp.pose[1] = .2 * n01(rng);
                smp.pose[2] = .3 * n01(rng);
                smp.pose[3] = y2 + noise_deg * n01(rng);
                smp.pose[4] = p1 + noise_deg * n01(rng);
                smp.pose[5] = r2 + noise_deg * n01(rng);
                out.push_back(smp);
                t += dt;
            }
        }
    }
    return out;
}

} // namespace tilt
