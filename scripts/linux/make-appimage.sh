#!/usr/bin/env bash
# Turns an installed Trackhat tree into an AppImage.
#
#   make-appimage.sh <AppDir> <output.AppImage> <tools-dir>
#
# <AppDir>/usr must hold `cmake --install` output (prefix /usr). <tools-dir> must hold
# linuxdeploy-x86_64.AppImage, linuxdeploy-plugin-qt-x86_64.AppImage and appimagetool-x86_64.AppImage.
# Environment: QMAKE (Qt's qmake), LD_LIBRARY_PATH (Qt, ONNX Runtime and other non-system libraries).
#
# Layout kept from the install: usr/bin/opentrack finds its modules, models and test-window assets in
# usr/libexec/opentrack (OPENTRACK_LIBRARY_PATH). Libraries the modules need (Qt, ONNX Runtime, OpenMP...)
# go to usr/lib. libstdc++ and libgcc_s are left to the system, so graphics drivers that need a newer
# libstdc++ still load.
set -euo pipefail

appdir=$(realpath "$1")
out=$(realpath -m "$2")
tools=$(realpath "$3")
here=$(dirname "$(realpath "$0")")
modules="$appdir/usr/libexec/opentrack"

export APPIMAGE_EXTRACT_AND_RUN=1 ARCH=x86_64 NO_STRIP=1

install -Dm644 "$here/trackhat-opentrack.desktop" "$appdir/usr/share/applications/trackhat-opentrack.desktop"
install -Dm644 "$here/trackhat-opentrack.png" "$appdir/usr/share/icons/hicolor/256x256/apps/trackhat-opentrack.png"
install -Dm644 "$here/apprun-hook.sh" "$appdir/apprun-hooks/trackhat.sh"

is_elf() { [ "$(head -c4 "$1" | od -An -c | tr -d ' ')" = '177ELF' ]; }

# Modules: every shared library in libexec/opentrack, except the Wine wrapper (run by the user's own
# Wine) and the X-Plane plugin (loaded by X-Plane; copied there by the user).
module_libs=()
while IFS= read -r -d '' f; do
    if is_elf "$f"; then module_libs+=("$f"); fi
done < <(find "$modules" -maxdepth 1 -type f -name '*.so' ! -name '*.exe.so' -print0)
echo "modules: ${#module_libs[@]}"

# Resolve modules against each other while linuxdeploy collects dependencies.
for f in "${module_libs[@]}"; do patchelf --set-rpath '$ORIGIN' "$f"; done
export LD_LIBRARY_PATH="$modules${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

deps_args=()
for f in "${module_libs[@]}"; do deps_args+=(--deploy-deps-only "$f"); done

# Qt plugins: platforms (xcb), image formats, TLS (update check), XCB GL integration (test window).
export EXTRA_PLATFORM_PLUGINS="libqoffscreen.so"
export EXTRA_QT_MODULES="network;opengl"
"$tools/linuxdeploy-x86_64.AppImage" --appdir "$appdir" \
    --executable "$appdir/usr/bin/opentrack" \
    "${deps_args[@]}" \
    --desktop-file "$appdir/usr/share/applications/trackhat-opentrack.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/256x256/apps/trackhat-opentrack.png" \
    --exclude-library 'libstdc++.so*' --exclude-library 'libgcc_s.so*' \
    --plugin qt

# linuxdeploy copies sibling modules to usr/lib as well; the originals in libexec/opentrack are the ones used.
for f in "${module_libs[@]}"; do rm -f "$appdir/usr/lib/$(basename "$f")"; done
rm -f "$appdir/usr/lib/libstdc++.so"* "$appdir/usr/lib/libgcc_s.so"*

# Final search paths, relative to each file.
for f in "$appdir"/usr/bin/*; do
    if is_elf "$f"; then patchelf --set-rpath '$ORIGIN/../libexec/opentrack:$ORIGIN/../lib' "$f"; fi
done
for f in "${module_libs[@]}"; do patchelf --set-rpath '$ORIGIN:$ORIGIN/../../lib' "$f"; done

# Libraries that linuxdeploy treats as always present but some systems lack. Each goes into its own folder
# usr/lib/fallback/<name>/, which AppRun adds to the search path only when the system has no <name>
# (apprun-hook.sh), so the system's copy always wins.
# - libOpenGL.so.0: Qt 6 needs it (GLVND). Missing on some GNOME desktops and minimal installs (Debian/Ubuntu
#   package libopengl0). It's the small GLVND front end; it uses the system's libGLdispatch and drivers.
# - libgpg-error.so.0: needed by the bundled libgcrypt (via libprocps/libsystemd); missing in minimal Fedora.
for lib in libOpenGL.so.0 libgpg-error.so.0; do
    mkdir -p "$appdir/usr/lib/fallback/$lib"
    cp -L "$(ldconfig -p | awk -v l="$lib" '$1 == l && /x86-64/ {print $NF; exit}')" "$appdir/usr/lib/fallback/$lib/$lib"
done

echo "--- AppRun"; cat "$appdir/AppRun" || true
echo "--- apprun-hooks"; ls -la "$appdir/apprun-hooks"
echo "--- usr/lib"; ls "$appdir/usr/lib"
echo "--- plugins"; find "$appdir/usr/plugins" -name '*.so' | sed "s|$appdir/||" | sort

# Every module's dependencies must resolve inside the AppDir or to a system library.
missing=0
for f in "$appdir/usr/bin/opentrack" "${module_libs[@]}"; do
    if env -u LD_LIBRARY_PATH ldd "$f" | grep -q 'not found'; then
        echo "::error::unresolved libraries in ${f#$appdir/}:"; env -u LD_LIBRARY_PATH ldd "$f" | grep 'not found'; missing=1
    fi
done
[ "$missing" = 0 ]

# What the AppImage expects from the system (documented in LINUX-USER-GUIDE.md).
echo "--- system libraries needed"
find "$appdir/usr" -type f \( -name '*.so*' -o -path '*/usr/bin/*' \) ! -name '*.exe.so' ! -name '*.xpl' -print0 |
    # (if/fi, not &&: with pipefail a last file that isn't ELF would fail the whole step; find's order varies)
    while IFS= read -r -d '' f; do if is_elf "$f"; then readelf -d "$f" 2>/dev/null | sed -n 's/.*NEEDED.*\[\(.*\)\]/\1/p'; fi; done |
    sort -u | while read -r lib; do
        [ -e "$appdir/usr/lib/$lib" ] || [ -e "$modules/$lib" ] || [ -e "$appdir/usr/lib/fallback/$lib/$lib" ] || echo "$lib"
    done

"$tools/appimagetool-x86_64.AppImage" --no-appstream "$appdir" "$out"
ls -la "$out"
