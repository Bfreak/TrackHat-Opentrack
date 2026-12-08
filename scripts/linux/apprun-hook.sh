# Trackhat AppImage start-up settings (sourced by AppRun).

# Global hotkeys (center, pause) use X11. On Wayland desktops run through XWayland so they keep
# working; set QT_QPA_PLATFORM yourself to override.
if [ -z "${QT_QPA_PLATFORM:-}" ]; then
    export QT_QPA_PLATFORM=xcb
fi

# Libraries most systems have (libOpenGL.so.0, libgpg-error.so.0): use the system's; only when one is
# missing, use the copy shipped in usr/lib/fallback/<name>/ (see make-appimage.sh).
_th_appdir="${APPDIR:-$(dirname "$(readlink -f "$0")")}"
_th_ldconfig=$(command -v ldconfig 2>/dev/null || echo /sbin/ldconfig)
_th_have=$("$_th_ldconfig" -p 2>/dev/null || true)
for _th_dir in "$_th_appdir"/usr/lib/fallback/*/; do
    [ -d "$_th_dir" ] || continue
    _th_lib=$(basename "$_th_dir")
    if ! printf '%s\n' "$_th_have" | grep -qF "$_th_lib "; then
        export LD_LIBRARY_PATH="${_th_dir%/}${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    fi
done
unset _th_appdir _th_ldconfig _th_have _th_dir _th_lib
