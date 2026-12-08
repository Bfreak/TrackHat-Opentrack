#!/usr/bin/env bash
# Runs smoke-test.sh inside a clean distro container (as root at first): installs what a desktop
# install already has (X libraries, Mesa, fonts) plus Xvfb, adds a normal user and runs the test as it.
#
#   docker run --rm -v "$PWD:/w" <image> bash /w/scripts/linux/container-test.sh /w/<file.AppImage> /w/<out-dir>
set -euo pipefail
app=$1 out=$2
here=$(dirname "$(realpath "$0")")

if command -v apt-get >/dev/null; then
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq
    apt-get install -y -qq xvfb libgl1 libegl1 libgl1-mesa-dri libfontconfig1 fonts-dejavu-core \
        libxkbcommon-x11-0 libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0 \
        libxcb-render-util0 libxcb-shape0 libxcb-xinerama0 libxcb-xkb1 libxcb-xinput0 libdbus-1-3 \
        procps >/dev/null
    apt-get install -y -qq libglib2.0-0t64 >/dev/null 2>&1 || apt-get install -y -qq libglib2.0-0 >/dev/null
elif command -v dnf >/dev/null; then
    dnf install -y -q xorg-x11-server-Xvfb mesa-dri-drivers mesa-libGL mesa-libEGL fontconfig dejavu-sans-fonts \
        libxkbcommon-x11 xcb-util-cursor xcb-util-wm xcb-util-image xcb-util-keysyms xcb-util-renderutil \
        dbus-libs glib2 procps-ng findutils which >/dev/null
elif command -v pacman >/dev/null; then
    pacman -Syu --noconfirm --quiet xorg-server-xvfb mesa fontconfig ttf-dejavu libxkbcommon-x11 xcb-util-cursor \
        xcb-util-wm xcb-util-image xcb-util-keysyms xcb-util-renderutil dbus glib2 procps-ng which >/dev/null
else
    echo "unknown distro"; exit 2
fi

. /etc/os-release
echo "distro: $PRETTY_NAME, glibc $(ldd --version | head -1 | awk '{print $NF}')"
useradd -m tester 2>/dev/null || true
mkdir -p "$out"; chmod 777 "$out"
cp "$app" /home/tester/app.AppImage
chmod 755 /home/tester/app.AppImage
chown tester /home/tester/app.AppImage
su tester -c "bash '$here/smoke-test.sh' /home/tester/app.AppImage '$out'"
