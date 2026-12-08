# Trackhat AppImage start-up settings (sourced by AppRun).

# Global hotkeys (center, pause) use X11. On Wayland desktops run through XWayland so they keep
# working; set QT_QPA_PLATFORM yourself to override.
if [ -z "${QT_QPA_PLATFORM:-}" ]; then
    export QT_QPA_PLATFORM=xcb
fi
