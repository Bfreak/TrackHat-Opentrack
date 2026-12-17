#!/usr/bin/env bash
# Headless check of a Trackhat AppImage: starts it on a virtual X server in each screenshot mode
# (main window + Options + Mapping, setup wizard pages, tilt recorder pages, test-window scenes), checks that each run
# saved its PNGs and exited cleanly, then starts it normally and checks it is still running after 15 s.
#
#   smoke-test.sh <file.AppImage> <output-dir>
#
# Needs Xvfb and must run as a normal user (opentrack refuses to run as root). No camera needed.
set -uo pipefail

app=$(realpath "$1")
out=$(realpath -m "$2")
mkdir -p "$out"
export APPIMAGE_EXTRACT_AND_RUN=1
export HOME="${HOME:-/tmp}"

if [ "$(id -u)" = 0 ]; then echo "run as a normal user"; exit 2; fi

Xvfb :99 -screen 0 1920x1080x24 -nolisten tcp >"$out/xvfb.log" 2>&1 &
xvfb=$!
trap 'kill $xvfb 2>/dev/null' EXIT
export DISPLAY=:99
for _ in $(seq 50); do [ -e /tmp/.X11-unix/X99 ] && break; sleep 0.1; done

fail=0
run_mode() {
    local name=$1 var=$2 min=$3
    local dir="$out/$name"
    mkdir -p "$dir"
    echo "== $name"
    # the test window renders and times 3 scenes with Mesa's software renderer: minutes on a CI machine
    env "$var=$dir" timeout 480 "$app" >"$dir/stdout.txt" 2>&1
    local rc=$?
    local n
    n=$(find "$dir" -name '*.png' | wc -l)
    echo "   exit $rc, $n png"
    if [ "$rc" != 0 ] || [ "$n" -lt "$min" ]; then
        echo "::error::$name: exit $rc, $n png (want 0 and >= $min)"; tail -n 30 "$dir/stdout.txt"; fail=1
    fi
}

run_mode ui      OPENTRACK_UI_SNAPSHOT            4
run_mode wizard  OPENTRACK_SETUP_WIZARD_SNAPSHOT  6
run_mode tilt    OPENTRACK_TILT_RECORDER_SNAPSHOT 8
run_mode scenes  OPENTRACK_HEAD_TEST_SNAPSHOT     12
[ -f "$out/scenes/log.txt" ] && { echo "   test window:"; sed 's/^/   /' "$out/scenes/log.txt"; }
grep -q "GL error" "$out/scenes/log.txt" 2>/dev/null && { echo "::error::test window reported a GL error"; fail=1; }

echo "== normal start (first run: the setup wizard opens)"
timeout 15 "$app" >"$out/normal-start.txt" 2>&1
rc=$?
if [ "$rc" = 124 ]; then echo "   still running after 15 s: ok"
else echo "::error::normal start exited with $rc"; tail -n 30 "$out/normal-start.txt"; fail=1; fi

exit $fail
