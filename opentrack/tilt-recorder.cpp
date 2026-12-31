#include "tilt-recorder.hpp"

#include "options/globals.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using tilt::step_kind;

static constexpr double pi = 3.14159265358979323846;
static constexpr double pace_period = 6;        // s per left-right (or up-down) cycle of the guide
static constexpr double sensor_timeout = 25;    // s to wait for the first frames after starting
static constexpr double stale_limit = 1.5;      // s without a new frame while recording: "can't see you"

// ---------------------------------------------------------------------------------------------
// the pacing guide: a dot to follow at an even speed (it shows the rhythm, not the tracking)

class pace_guide final : public QWidget
{
public:
    explicit pace_guide(QWidget* parent) : QWidget(parent) { setMinimumSize(420, 220); }

    void set(step_kind k, double phase_seconds, bool moving)
    {
        kind = k; t = phase_seconds; move = moving;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor(0x17, 0x17, 0x1E));
        const QPointF c = QRectF(rect()).center();
        const double w = std::sin(2 * pi * t / pace_period) * (move ? 1 : 0);
        const QColor track(167, 139, 250, 70), dot(0xE0, 0x2E, 0x2E), muted(0x9A, 0x9A, 0xA8);
        QFont f = font(); f.setPointSizeF(9); p.setFont(f);

        switch (kind)
        {
        case tilt::sweep_yaw: {
            const double half = width() * .38;
            p.setPen(QPen(track, 6, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(c.x() - half, c.y()), QPointF(c.x() + half, c.y()));
            p.setPen(muted);
            p.drawText(QRectF(c.x() - half - 60, c.y() + 14, 120, 18), Qt::AlignCenter, tilt_recorder::tr("left"));
            p.drawText(QRectF(c.x() + half - 60, c.y() + 14, 120, 18), Qt::AlignCenter, tilt_recorder::tr("right"));
            p.setPen(Qt::NoPen); p.setBrush(dot);
            p.drawEllipse(QPointF(c.x() + half * w, c.y()), 13, 13);
            break;
        }
        case tilt::sweep_pitch: {
            const double half = height() * .36;
            p.setPen(QPen(track, 6, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(c.x(), c.y() - half), QPointF(c.x(), c.y() + half));
            p.setPen(muted);
            p.drawText(QRectF(c.x() + 18, c.y() - half - 9, 120, 18), Qt::AlignLeft | Qt::AlignVCenter, tilt_recorder::tr("up"));
            p.drawText(QRectF(c.x() + 18, c.y() + half - 9, 120, 18), Qt::AlignLeft | Qt::AlignVCenter, tilt_recorder::tr("down"));
            p.setPen(Qt::NoPen); p.setBrush(dot);
            p.drawEllipse(QPointF(c.x(), c.y() - half * w), 13, 13);
            break;
        }
        case tilt::sweep_roll: {
            // a head outline (circle) with a line through it that tilts like the head should
            const double r = height() * .32, a = w * 25 * pi / 180;
            p.setPen(QPen(track, 4));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(c, r, r);
            p.setPen(QPen(dot, 6, Qt::SolidLine, Qt::RoundCap));
            const QPointF d(std::sin(a) * r, -std::cos(a) * r);
            p.drawLine(c - d * .9, c + d * 1.25);
            p.setPen(muted);
            p.drawText(QRectF(c.x() - r - 130, c.y() - 9, 110, 18), Qt::AlignRight | Qt::AlignVCenter, tilt_recorder::tr("left ear down"));
            p.drawText(QRectF(c.x() + r + 20, c.y() - 9, 120, 18), Qt::AlignLeft | Qt::AlignVCenter, tilt_recorder::tr("right ear down"));
            break;
        }
        default: {
            p.setPen(QPen(track, 3));
            p.drawLine(QPointF(c.x() - 30, c.y()), QPointF(c.x() + 30, c.y()));
            p.drawLine(QPointF(c.x(), c.y() - 30), QPointF(c.x(), c.y() + 30));
            p.setPen(Qt::NoPen); p.setBrush(dot);
            p.drawEllipse(c, 9, 9);
            break;
        }
        }
    }

private:
    step_kind kind = tilt::still;
    double t = 0;
    bool move = false;
};

// ---------------------------------------------------------------------------------------------

const std::vector<tilt_recorder::step>& tilt_recorder::steps()
{
    // two guide cycles per sweep (12 s), roll a little shorter: it's the least comfortable
    static const std::vector<step> ret {
        { tilt::still, 5 },
        { tilt::sweep_yaw, 12 },
        { tilt::sweep_pitch, 12 },
        { tilt::sweep_roll, 12 },
    };
    return ret;
}

static double total_seconds()
{
    double s = 0;
    for (const auto& st : tilt_recorder::steps())
        s += st.seconds + tilt_recorder::prepare_seconds;
    return s * tilt_recorder::rounds;
}

static QLabel* label(const QString& text, const char* object_name = nullptr)
{
    auto* l = new QLabel(text);
    l->setWordWrap(true);
    l->setTextFormat(Qt::RichText);
    if (object_name)
        l->setObjectName(object_name);
    return l;
}

static void restyle(QWidget* w, const char* object_name)
{
    w->setObjectName(object_name);
    w->style()->unpolish(w);
    w->style()->polish(w);
}

QString tilt_recorder::instruction(step_kind k)
{
    switch (k)
    {
    case tilt::sweep_yaw:
        return tr("Turn your head slowly left and right, following the dot. Go as far as you can while still "
                  "seeing the screen. Keep your chin level; don't nod or tilt on purpose.");
    case tilt::sweep_pitch:
        return tr("Nod slowly up and down, following the dot. Keep facing the screen; don't turn or tilt on purpose.");
    case tilt::sweep_roll:
        return tr("Tilt your head slowly towards one shoulder, then the other, following the line. "
                  "Keep facing the screen; don't turn or nod on purpose.");
    default:
        return tr("Look at the middle of the screen as you normally sit, and hold still.");
    }
}

static QString step_title(step_kind k)
{
    switch (k)
    {
    case tilt::sweep_yaw: return tilt_recorder::tr("Turn left and right");
    case tilt::sweep_pitch: return tilt_recorder::tr("Nod up and down");
    case tilt::sweep_roll: return tilt_recorder::tr("Tilt side to side");
    default: return tilt_recorder::tr("Hold still");
    }
}

tilt_recorder::tilt_recorder(hooks h_, QWidget* parent) : QDialog(parent), h(std::move(h_))
{
    setWindowTitle(tr("TrackHat tilt recorder"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setModal(false);
    setFixedSize(820, 700);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(22, 18, 22, 16);
    pages = new QStackedWidget(this);
    root->addWidget(pages);

    // intro
    {
        auto* w = new QWidget;
        auto* l = new QVBoxLayout(w);
        l->setSpacing(14);
        l->addWidget(label(tr("Tilt recorder"), "wizardTitle"));
        l->addWidget(label(tr("This measures whether the sensor sees your head movements a little \"crooked\": "
                              "for example whether the view also drifts up or down when you only turn left and right. "
                              "If it does by the same amount every time, the sensor is probably tilted and a fixed "
                              "correction would help. If it changes every time, it is your own movement.")));
        l->addWidget(label(tr("<b>How it works</b><ol style='margin-left:-20px'>"
                              "<li>Hold still for a few seconds</li>"
                              "<li>Turn left and right</li>"
                              "<li>Nod up and down</li>"
                              "<li>Tilt side to side</li></ol>"
                              "All of that %1 times, about %2 minutes in all. Follow the moving dot at its speed. "
                              "Your tracking isn't shown while recording, on purpose: move the way you normally would.")
                           .arg(rounds).arg(qRound(total_seconds() / 30) / 2.)));
        l->addWidget(label(tr("Sit as you do when you play, with the sensor where it normally is. "
                              "Nothing in your profile is changed. The recording is saved in your settings folder "
                              "(tilt-recordings) so you can send it to TrackHat."), "wizardMuted"));
        intro_error = label({}, "wizardWarn");
        l->addWidget(intro_error);
        l->addStretch(1);
        auto* row = new QHBoxLayout;
        auto* close_b = new QPushButton(tr("Close"));
        auto* start_b = new QPushButton(tr("Start recording"));
        start_b->setObjectName("wizardPrimary");
        row->addWidget(close_b);
        row->addStretch(1);
        row->addWidget(start_b);
        l->addLayout(row);
        connect(close_b, &QPushButton::clicked, this, &QDialog::close);
        connect(start_b, &QPushButton::clicked, this, &tilt_recorder::start);
        pages->addWidget(w);
    }

    // recording
    {
        auto* w = new QWidget;
        auto* l = new QVBoxLayout(w);
        l->setSpacing(12);
        rec_step = label({}, "wizardStep");
        rec_title = label({}, "wizardTitle");
        rec_text = label({});
        rec_text->setMinimumHeight(60);
        rec_text->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        guide = new pace_guide(w);
        rec_bar = new QProgressBar;
        rec_bar->setTextVisible(false);
        rec_bar->setRange(0, 1000);
        rec_status = label({}, "wizardMuted");
        rec_total = new QProgressBar;
        rec_total->setRange(0, 1000);
        rec_total->setFormat(tr("all rounds: %p%"));
        l->addWidget(rec_step);
        l->addWidget(rec_title);
        l->addWidget(rec_text);
        l->addWidget(guide, 1);
        l->addWidget(rec_bar);
        l->addWidget(rec_status);
        l->addWidget(rec_total);
        auto* row = new QHBoxLayout;
        auto* cancel_b = new QPushButton(tr("Cancel"));
        row->addWidget(cancel_b);
        row->addStretch(1);
        l->addLayout(row);
        connect(cancel_b, &QPushButton::clicked, this, [this] { cancel(); });
        pages->addWidget(w);
    }

    // results
    {
        auto* w = new QWidget;
        auto* l = new QVBoxLayout(w);
        l->setSpacing(12);
        l->addWidget(label(tr("Results"), "wizardTitle"));
        auto* card = new QWidget;
        card->setObjectName("wizardCard");
        results_list = new QVBoxLayout(card);
        results_list->setContentsMargins(16, 14, 16, 14);
        results_list->setSpacing(10);
        l->addWidget(card);
        l->addStretch(1);
        results_saved = label({}, "wizardMuted");
        results_saved->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->addWidget(results_saved);
        auto* row = new QHBoxLayout;
        auto* close_b = new QPushButton(tr("Close"));
        auto* folder_b = new QPushButton(tr("Open folder"));
        auto* again_b = new QPushButton(tr("Record again"));
        again_b->setObjectName("wizardPrimary");
        row->addWidget(close_b);
        row->addWidget(folder_b);
        row->addStretch(1);
        row->addWidget(again_b);
        l->addLayout(row);
        connect(close_b, &QPushButton::clicked, this, &QDialog::close);
        connect(folder_b, &QPushButton::clicked, this, [this] {
            if (!saved_dir.isEmpty())
                QDesktopServices::openUrl(QUrl::fromLocalFile(saved_dir));
        });
        connect(again_b, &QPushButton::clicked, this, &tilt_recorder::start);
        pages->addWidget(w);
    }

    timer.setTimerType(Qt::PreciseTimer);
    timer.setInterval(5);
    connect(&timer, &QTimer::timeout, this, &tilt_recorder::tick);
    pages->setCurrentIndex(p_intro);
}

tilt_recorder::~tilt_recorder() = default;

void tilt_recorder::start()
{
    intro_error->clear();
    samples.clear();
    round = 0; step_index = 0;
    have_raw = false;
    stale_seconds = 0;
    if (!(h.is_tracking && h.is_tracking()))
    {
        if (!h.start_tracking)
            return;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        h.start_tracking();
        QApplication::restoreOverrideCursor();
        if (!(h.is_tracking && h.is_tracking()))
        {
            pages->setCurrentIndex(p_intro);
            intro_error->setText(tr("The sensor didn't start. Is it plugged in?"));
            return;
        }
        started_tracking = true;
    }
    clock.start();
    ph = waiting_for_sensor;
    wait_start = phase_start = 0;
    pages->setCurrentIndex(p_recording);
    show_step_text();
    timer.start();
}

void tilt_recorder::cancel(const QString& why)
{
    timer.stop();
    ph = idle;
    samples.clear();
    pages->setCurrentIndex(p_intro);
    intro_error->setText(why);
}

void tilt_recorder::show_step_text()
{
    const step& st = steps()[step_index];
    rec_step->setText(tr("Round %1 of %2 · step %3 of %4").arg(round + 1).arg(rounds).arg(step_index + 1).arg(steps().size()));
    rec_title->setText(ph == waiting_for_sensor ? tr("Starting the sensor...") :
                       ph == preparing ? tr("Next: %1").arg(step_title(st.kind)) : step_title(st.kind));
    rec_text->setText(ph == waiting_for_sensor ? tr("Look at the screen. Recording starts as soon as the sensor sees you.")
                                               : instruction(st.kind));
}

void tilt_recorder::tick()
{
    const double now = clock.nsecsElapsed() * 1e-9;

    double raw[6];
    bool fresh = false;
    if (h.raw_pose && h.raw_pose(raw))
    {
        bool finite = true;
        for (double v : raw)
            finite &= std::isfinite(v);
        fresh = finite && (!have_raw || !std::equal(raw, raw + 6, last_raw));
        if (fresh)
        {
            std::copy(raw, raw + 6, last_raw);
            have_raw = true;
            last_fresh = now;
        }
    }
    if (!(h.is_tracking && h.is_tracking()))
    {
        cancel(tr("Tracking was stopped, so the recording was cancelled."));
        return;
    }

    const step& st = steps()[step_index];
    const double in_phase = now - phase_start;

    switch (ph)
    {
    case idle:
        return;
    case waiting_for_sensor:
        // the camera opens on the tracker thread several seconds after Start; wait for a steady stream
        guide->set(tilt::still, 0, false);
        if (have_raw && now - last_fresh < .2 && in_phase > 1)
        {
            ph = preparing;
            phase_start = now;
            show_step_text();
        }
        else if (in_phase > sensor_timeout)
            cancel(tr("The sensor didn't send any tracking. Is your face in view of it?"));
        return;
    case preparing: {
        const double left = prepare_seconds - in_phase;
        rec_status->setText(tr("Starting in %1...").arg(std::max(1, (int)std::ceil(left))));
        restyle(rec_status, "wizardMuted");
        rec_bar->setValue(0);
        guide->set(st.kind, 0, false);
        if (left <= 0)
        {
            ph = recording;
            phase_start = now;
            stale_seconds = 0;
            show_step_text();
        }
        break;
    }
    case recording: {
        if (fresh)
        {
            tilt::sample s;
            s.t = now;
            s.round = round;
            s.step = st.kind;
            std::copy(raw, raw + 6, s.pose);
            samples.push_back(s);
        }
        const bool lost = now - last_fresh > stale_limit;
        rec_status->setText(lost ? tr("The sensor can't see you right now. Keep within view of it.") : tr("Recording..."));
        restyle(rec_status, lost ? "wizardWarn" : "wizardMuted");
        guide->set(st.kind, in_phase, true);
        rec_bar->setValue(int(1000 * std::clamp(in_phase / st.seconds, 0., 1.)));
        if (in_phase >= st.seconds)
        {
            ph = preparing;
            phase_start = now;
            if (++step_index >= (int)steps().size())
            {
                step_index = 0;
                if (++round >= rounds)
                {
                    finish();
                    return;
                }
            }
            show_step_text();
        }
        break;
    }
    }

    // overall progress
    double done = 0;
    for (int r = 0; r < rounds; r++)
        for (int i = 0; i < (int)steps().size(); i++)
        {
            const double len = steps()[i].seconds + prepare_seconds;
            if (r < round || (r == round && i < step_index))
                done += len;
            else if (r == round && i == step_index)
                done += ph == preparing ? std::min(in_phase, prepare_seconds) : prepare_seconds + std::min(in_phase, steps()[i].seconds);
        }
    rec_total->setValue(int(1000 * done / total_seconds()));
}

void tilt_recorder::finish()
{
    timer.stop();
    ph = idle;
    const tilt::report r = tilt::analyse(samples);

    QString saved;
    const QString dir = !save_dir_override.isEmpty() ? save_dir_override
                                                     : QDir(options::globals::ini_directory()).filePath(QStringLiteral("tilt-recordings"));
    if (QDir().mkpath(dir))
    {
        const QString base = QDir(dir).filePath(QDateTime::currentDateTime().toString(QStringLiteral("'tilt-'yyyyMMdd-HHmmss")));
        QFile csv(base + ".csv"), txt(base + ".txt");
        if (csv.open(QFile::WriteOnly | QFile::Text) && txt.open(QFile::WriteOnly | QFile::Text))
        {
            csv.write(QByteArray::fromStdString(tilt::to_csv(samples)));
            txt.write(QByteArray::fromStdString(tilt::format_report(r)));
            saved = QDir::toNativeSeparators(base) + ".csv / .txt";
            saved_dir = dir;
        }
    }
    if (started_tracking && h.stop_tracking)
    {
        h.stop_tracking();
        started_tracking = false;
    }
    show_results(r, saved);
    if (on_finished)
        on_finished();
}

void tilt_recorder::live_test(const QString& dir, std::function<void()> done)
{
    QDir().mkpath(dir);
    save_dir_override = dir;
    on_finished = [this, dir, done] {
        QApplication::processEvents();
        grab().save(QDir(dir).filePath("live-test-results.png"));
        done();
    };
    start();
}

void tilt_recorder::show_results(const tilt::report& r, const QString& saved_to)
{
    while (QLayoutItem* it = results_list->takeAt(0))
    {
        delete it->widget();
        delete it;
    }
    for (const tilt::finding& f : tilt::findings(r))
    {
        auto* l = label(QString::fromStdString(f.text).toHtmlEscaped(),
                        f.level == 2 ? "wizardWarn" : f.level == 0 ? "wizardOk" : nullptr);
        results_list->addWidget(l);
    }
    results_saved->setText(saved_to.isEmpty() ? tr("The recording couldn't be saved.")
                                              : tr("Saved: %1").arg(saved_to.toHtmlEscaped()));
    pages->setCurrentIndex(p_results);
}

void tilt_recorder::closeEvent(QCloseEvent* e)
{
    timer.stop();
    ph = idle;
    if (started_tracking && h.stop_tracking)
        h.stop_tracking();
    started_tracking = false;
    e->accept();
}

void tilt_recorder::snapshot(const QString& dir)
{
    QDir().mkpath(dir);
    auto save = [&](const QString& name) {
        QApplication::processEvents();
        grab().save(QDir(dir).filePath(name + ".png"));
    };
    save("tilt-0-intro");
    pages->setCurrentIndex(p_recording);
    ph = waiting_for_sensor; round = 0; step_index = 0;
    show_step_text(); rec_status->clear(); rec_total->setValue(0); guide->set(tilt::still, 0, false);
    save("tilt-1-starting");
    const double at[] = { 0, 1.2, 4.1, 2.6 };
    for (int i = 0; i < (int)steps().size(); i++)
    {
        step_index = i; round = i == 3 ? 2 : 0;
        ph = i == 0 ? preparing : recording;
        show_step_text();
        rec_status->setText(i == 0 ? tr("Starting in %1...").arg(2) : tr("Recording..."));
        restyle(rec_status, "wizardMuted");
        rec_bar->setValue(i == 0 ? 0 : int(1000 * at[i] / steps()[i].seconds));
        rec_total->setValue(i * 80 + (i == 3 ? 650 : 0));
        guide->set(steps()[i].kind, at[i], i != 0);
        save(QStringLiteral("tilt-2-step%1-%2").arg(i + 1).arg(tilt::step_name(steps()[i].kind)));
    }
    ph = idle;

    // results from synthetic recordings: a tilted sensor (5 deg roll, 3 deg pitch), and a level one
    // with a person who moves differently every round
    struct cfg { const char* name; double roll, pitch, noise, wobble; };
    for (const cfg& c : { cfg { "tilted", 5, 3, .3, .01 }, cfg { "level-varies", 0, 0, .3, .08 } })
    {
        const auto s = tilt::synthetic(rounds, c.roll, c.pitch, c.noise, c.wobble, 42);
        const tilt::report r = tilt::analyse(s);
        const QString base = QDir(dir).filePath(QStringLiteral("synthetic-%1").arg(c.name));
        if (QFile f(base + ".csv"); f.open(QFile::WriteOnly | QFile::Text))
            f.write(QByteArray::fromStdString(tilt::to_csv(s)));
        if (QFile f(base + ".txt"); f.open(QFile::WriteOnly | QFile::Text))
            f.write(QByteArray::fromStdString(tilt::format_report(r)));
        show_results(r, QDir::toNativeSeparators(base) + ".csv / .txt");
        save(QStringLiteral("tilt-3-results-%1").arg(c.name));
    }
}
