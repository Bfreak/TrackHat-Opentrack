/* Trackhat: tilt recorder (2026.1). A guided recording of the raw tracker pose: hold still, then turn, nod and
 * tilt the head, in 3 rounds (about 2.5 minutes). Measures how much each rotation axis moves along with another
 * and whether that is the same every round (the sensor's tilt, worth correcting) or not (the person's own
 * movement). Saves the samples (.csv) and a report (.txt) in <settings>/tilt-recordings. The live reading is
 * hidden while recording, so the person doesn't steer by it. Opened from Options. See
 * docs/trackhat/TILT-RECORDER.md; the maths is in tilt-analysis.*. */
#pragma once

#include "tilt-analysis.hpp"

#include <QDialog>
#include <QElapsedTimer>
#include <QTimer>

#include <functional>
#include <vector>

class QLabel;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;
class pace_guide;

class tilt_recorder final : public QDialog
{
    Q_OBJECT

public:
    struct hooks
    {
        std::function<bool()> is_tracking;
        std::function<void()> start_tracking;            // blocks while the model loads
        std::function<void()> stop_tracking;
        std::function<bool(double* raw6)> raw_pose;      // tracker output before centering/mapping
    };

    explicit tilt_recorder(hooks h, QWidget* parent = nullptr);
    ~tilt_recorder() override;

    // Development aid: saves the pages (recording steps, a result from synthetic data) as PNGs, plus the
    // synthetic recording's .csv and .txt, into `dir`.
    void snapshot(const QString& dir);

    // Development aid (OPENTRACK_TILT_RECORDER_LIVE_TEST): runs a whole recording against `fake` hooks, then
    // saves the result page and the files into `dir` and calls `done`.
    void live_test(const QString& dir, std::function<void()> done);
    // what the recorder is asking for right now (for the fake head of live_test)
    bool is_recording() const { return ph == recording; }
    tilt::step_kind current_kind() const { return steps()[step_index].kind; }

    struct step { tilt::step_kind kind; double seconds; };
    static const std::vector<step>& steps();     // one round
    static constexpr int rounds = 3;
    static constexpr double prepare_seconds = 3;

private:
    enum page { p_intro, p_recording, p_results };
    enum phase { idle, waiting_for_sensor, preparing, recording };

    void start();
    void cancel(const QString& why = {});
    void tick();
    void finish();
    void show_results(const tilt::report& r, const QString& saved_to);
    void show_step_text();
    void closeEvent(class QCloseEvent* e) override;

    static QString instruction(tilt::step_kind k);

    hooks h;
    bool started_tracking = false;

    QStackedWidget* pages = nullptr;
    QLabel* intro_error = nullptr;

    QLabel* rec_step = nullptr;
    QLabel* rec_title = nullptr;
    QLabel* rec_text = nullptr;
    QLabel* rec_status = nullptr;
    QProgressBar* rec_bar = nullptr;
    QProgressBar* rec_total = nullptr;
    pace_guide* guide = nullptr;

    QVBoxLayout* results_list = nullptr;
    QLabel* results_saved = nullptr;
    QString saved_dir;
    QString save_dir_override;                   // live_test
    std::function<void()> on_finished;           // live_test

    QTimer timer;
    QElapsedTimer clock;
    phase ph = idle;
    int round = 0, step_index = 0;
    double phase_start = 0, last_fresh = 0, wait_start = 0;
    double last_raw[6] {};
    bool have_raw = false;
    double stale_seconds = 0;
    std::vector<tilt::sample> samples;
};
