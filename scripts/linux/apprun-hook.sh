# Trackhat AppImage start-up settings (sourced by AppRun).

# Global hotkeys (center, pause) use X11. On Wayland desktops run through XWayland so they keep
# working; set QT_QPA_PLATFORM yourself to override.
if [ -z "${QT_QPA_PLATFORM:-}" ]; then
    export QT_QPA_PLATFORM=xcb
fi

# Qt needs libOpenGL.so.0 (GLVND). Use the system's; only when there is none, use the copy shipped in
# usr/lib/fallback (see make-appimage.sh).
_th_appdir="${APPDIR:-$(dirname "$(readlink -f "$0")")}"
_th_ldconfig=$(command -v ldconfig 2>/dev/null || echo /sbin/ldconfig)
if ! "$_th_ldconfig" -p 2>/dev/null | grep -q 'libOpenGL\.so\.0 '; then
    export LD_LIBRARY_PATH="$_th_appdir/usr/lib/fallback${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
unset _th_appdir _th_ldconfig
