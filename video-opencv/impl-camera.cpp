#include "impl.hpp"
#include "compat/sleep.hpp"
#include "video-property-page.hpp"
#include <opencv2/core/utils/logger.hpp>
#include <QDebug>
#include <cmath>

namespace opencv_camera_impl {

cam::cam(int idx) : idx(idx)
{
}

cam::~cam()
{
    stop();
}

void cam::stop()
{
    if (cap)
    {
        if (cap->isOpened())
            cap->release();
        cap = std::nullopt;
    }
    mat = cv::Mat();
    frame_ = { {}, false };
}

bool cam::is_open()
{
    return !!cap;
}

void cam::set_exposure(exposure_preset e)
{
#ifdef __linux__
    // Trackhat: V4L2 takes the exposure time in 100 us units and only after auto exposure is
    // switched to manual (1). These match DirectShow's -6/-5/-4 (2^-n s): 15.6, 31.3 and 62.5 ms.
    // Not yet calibrated on the sensor under Linux.
    {
        int v4l2_exposure = 0;
        switch (e)
        {
            using enum exposure_preset;
            case range_near: v4l2_exposure = 156; break;
            case range_medium: v4l2_exposure = 312; break;
            case range_far: v4l2_exposure = 625; break;
            default: break;
        }
        if (v4l2_exposure > 0)
        {
            cap->set(cv::CAP_PROP_AUTO_EXPOSURE, 1);
            cap->set(cv::CAP_PROP_EXPOSURE, v4l2_exposure);
            constexpr struct { int prop, value; } props[] = {
                { cv::CAP_PROP_BRIGHTNESS,      0 },
                { cv::CAP_PROP_SHARPNESS,       3 },
                { cv::CAP_PROP_CONTRAST,       32 },
                { cv::CAP_PROP_HUE,             0 },
                { cv::CAP_PROP_SATURATION,      0 },
                { cv::CAP_PROP_GAMMA,         100 },
                { cv::CAP_PROP_BACKLIGHT,       1 },
                { cv::CAP_PROP_GAIN,            0 },
            };
            for (const auto [prop, value] : props)
                cap->set(prop, value);
            return;
        }
    }
#endif
    switch (e)
    {
        using enum exposure_preset;
        case range_near: cap->set(cv::CAP_PROP_EXPOSURE, -6); qDebug() << "near"; break;
        case range_medium: cap->set(cv::CAP_PROP_EXPOSURE, -5); qDebug() << "medium"; break;
        case range_far: cap->set(cv::CAP_PROP_EXPOSURE, -4); qDebug() << "far"; break;
        default: break;
    }

    switch (e)
    {
    using enum exposure_preset;
    default:
        break;
    case automatic: {
        // DirectShow turns auto exposure on for 1; V4L2 uses 3 (aperture priority).
#ifdef _WIN32
        constexpr int auto_on = 1;
#else
        constexpr int auto_on = 3;
#endif
        constexpr struct {
            int prop, value;
        } props[] = {
            { cv::CAP_PROP_BRIGHTNESS,      0 },
            { cv::CAP_PROP_SHARPNESS,       3 },
            { cv::CAP_PROP_CONTRAST,       32 },
            { cv::CAP_PROP_HUE,             0 },
            { cv::CAP_PROP_SATURATION,      0 },
            { cv::CAP_PROP_GAMMA,         100 },
            { cv::CAP_PROP_BACKLIGHT,       1 },
            { cv::CAP_PROP_GAIN,            0 },
        };
        for (const auto [prop, value] : props)
            cap->set(prop, value);
        const bool ok = cap->set(cv::CAP_PROP_AUTO_EXPOSURE, auto_on);
        qDebug() << "auto exposure" << (ok ? "on" : "not supported by camera")
                 << "readback" << cap->get(cv::CAP_PROP_AUTO_EXPOSURE);
        break;
    }
    case range_near:
    case range_medium:
    case range_far: {
        constexpr struct {
            int prop, value;
        } props[] = {
            { cv::CAP_PROP_AUTO_EXPOSURE,   0 },
            { cv::CAP_PROP_BRIGHTNESS,      0 },
            { cv::CAP_PROP_SHARPNESS,       3 },
            { cv::CAP_PROP_BRIGHTNESS,      0 },
            { cv::CAP_PROP_SHARPNESS,       3 },
            { cv::CAP_PROP_CONTRAST,       32 },
            { cv::CAP_PROP_HUE,             0 },
            { cv::CAP_PROP_SATURATION,      0 },
            { cv::CAP_PROP_SHARPNESS,       3 },
            { cv::CAP_PROP_GAMMA,         100 },
            { cv::CAP_PROP_BACKLIGHT,       1 },
            { cv::CAP_PROP_GAIN,            0 },
        };
        for (const auto [prop, value] : props)
            cap->set(prop, value);
    }
    }
}

bool cam::start(info& args)
{
    stop();
    cv::utils::logging::setLogLevel(cv::utils::logging::LogLevel::LOG_LEVEL_WARNING);
    cap.emplace(idx, video_capture_backend);

#if defined _WIN32
    // Trackhat: with DirectShow, setting the frame size or FPS stops and restarts the camera (~2 s each
    // with the sensor, also when the value doesn't change). The sensor already opens at 640x480 MJPEG
    // at its full ~58 fps, so only change what differs. FPS reads 0 when DirectShow doesn't report it;
    // then it is left alone. Measured 2026-11-18: first frame ~6 s before, see docs/trackhat/STATUS.md.
    {
        const int mjpg = cv::VideoWriter::fourcc('M', 'J', 'P', 'G');
        if (args.width > 0 && args.height > 0 &&
            ((int)cap->get(cv::CAP_PROP_FRAME_WIDTH) != args.width || (int)cap->get(cv::CAP_PROP_FRAME_HEIGHT) != args.height))
        {
            cap->set(cv::CAP_PROP_FRAME_WIDTH,  args.width);
            cap->set(cv::CAP_PROP_FRAME_HEIGHT, args.height);
        }
        if (const double fps = cap->get(cv::CAP_PROP_FPS); args.fps > 0 && fps > 0 && std::abs(fps - args.fps) > 1)
            cap->set(cv::CAP_PROP_FPS, args.fps);
        if (args.use_mjpeg && (int)cap->get(cv::CAP_PROP_FOURCC) != mjpg)
            cap->set(cv::CAP_PROP_FOURCC, mjpg);
    }
#else
#   if !defined __APPLE__
    if (args.use_mjpeg)
        cap->set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
#   endif

    if (args.width > 0 && args.height > 0)
    {
        cap->set(cv::CAP_PROP_FRAME_WIDTH,  args.width);
        cap->set(cv::CAP_PROP_FRAME_HEIGHT, args.height);
    }
    if (args.fps > 0)
        cap->set(cv::CAP_PROP_FPS, args.fps);

#   if defined __APPLE__
    if (args.use_mjpeg)
        cap->set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
#   endif
#endif

    set_exposure(*s.exposure);
    writes = 3;

    if (!cap->isOpened())
        goto fail;

    if (!get_frame_())
        goto fail;

    return true;

fail:
    stop();
    return false;
}

bool cam::get_frame_()
{
    if (!is_open())
        return false;

    auto e = *s.exposure;
    if (e != exposure)
    {
        writes = 2;
        exposure = e;
        set_exposure(e);
    }
    else if (writes > 0)
    {
        writes--;
        set_exposure(e);
    }

    for (unsigned i = 0; i < 10; i++)
    {
        if (cap->read(mat))
        {
            frame_.data = mat.data;
            frame_.width = mat.cols;
            frame_.height = mat.rows;
            frame_.stride = (int)mat.step.p[0];
            if (mat.step.p[0] == (unsigned)frame_.width * mat.elemSize())
                frame_.stride = cv::Mat::AUTO_STEP;

            frame_.channels = mat.channels();

            return true;
        }
        portable::sleep(50);
    }

    return false;
}

std::tuple<const frame&, bool> cam::get_frame()
{
    bool ret = get_frame_();
    return { frame_, ret };
}

bool cam::show_dialog()
{
    if (is_open())
        return video_property_page::show_from_capture(*cap, idx);
    else
        return video_property_page::show(idx);
}

} // ns opencv_camera_impl
