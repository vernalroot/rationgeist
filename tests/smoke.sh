#!/usr/bin/env bash
# Run only on a disposable X server in a private D-Bus session.
set -euo pipefail
if [[ ${RG_TEST_DISPLAY:-} != yes ]]; then
    exec dbus-run-session -- xvfb-run -a -s "-screen 0 1440x1024x24" env RG_TEST_DISPLAY=yes "$0" "$@"
fi
export HOME="$(mktemp -d)"
trap 'rm -rf "$HOME"' EXIT
export XDG_RUNTIME_DIR="$HOME/run" XDG_CONFIG_HOME="$HOME/config" XDG_DATA_HOME="$HOME/data"
mkdir -m700 "$XDG_RUNTIME_DIR"
# Keep the offline UI test independent of GitHub.
mkdir -p "$XDG_CONFIG_HOME/rationgeist"
config="$XDG_CONFIG_HOME/rationgeist/rationgeist.conf"
printf '[updates]\ndaily=false\n' > "$config"
export PATH="$PWD/tests:$PATH"
app=${1:-build/Rationgeist.AppDir/AppRun}
openbox >/dev/null 2>&1 &
sleep .4
"$app" --check | grep "68% left"
if FAKE_MODE=auth "$app" --check 2>"$HOME/error"; then exit 1; fi
grep "Sign in" "$HOME/error"
if FAKE_MODE=none "$app" --check 2>"$HOME/error"; then exit 1; fi
grep "no weekly" "$HOME/error"
"$app" --integrate
test -s "$XDG_CONFIG_HOME/autostart/rationgeist.desktop"
test -s "$XDG_DATA_HOME/applications/rationgeist.desktop"
dbus-monitor --session "type='method_call',interface='org.freedesktop.Notifications',member='Notify'" > "$HOME/notices" &
monitor=$!
sleep .2
export RESET_AT=$(($(date +%s)+4)) USED=100
: >"$HOME/calls"
"$app" &
pid=$!
findwin(){ timeout 5 xdotool search --sync --onlyvisible --name '^Rationgeist$' | head -1; }
id=$(findwin)
sleep .5
xdotool mousemove --window "$id" 84 76 mousedown 1 mousemove --sync 480 376 mouseup 1
sleep .5
xdotool getwindowgeometry "$id" | tee "$HOME/geometry"
grep '168x188' "$HOME/geometry"
grep '396,300' "$HOME/geometry"
xdotool mousemove --window "$id" 84 161 click 1
sleep .5
xprop -id "$id" _NET_WM_STATE | grep ABOVE
xdotool mousemove --window "$id" 129 161 click 1
sid=$(timeout 4 xdotool search --sync --onlyvisible --name '^Rationgeist settings$' | head -1)
xdotool getwindowgeometry "$sid"
xdotool key Escape
sleep .4
grep -x 'dialNotches=7' "$config"
test "$(wc -l < "$HOME/calls")" = 1
sleep 3
test "$(wc -l < "$HOME/calls")" = 2
xdotool mousemove --window "$id" 39 161 click 1
sleep .6
test "$(wc -l < "$HOME/calls")" = 3
xdotool windowactivate --sync "$id" key alt+F4
wait "$pid"
# A saved count outside the supported choices should reopen at seven.
sed -i 's/^dialNotches=7$/dialNotches=9/' "$config"
"$app" &
pid=$!
id=$(findwin)
sleep .5
xdotool getwindowgeometry "$id" | grep '396,300'
xprop -id "$id" _NET_WM_STATE | grep ABOVE
drag() {
    xdotool mousemove --window "$id" "$1" "$2" mousedown 1 mousemove --sync "$3" "$4" mouseup 1
    sleep .3
    local geometry
    geometry=$(xdotool getwindowgeometry "$id")
    echo "$geometry"
    grep -q "Position: $5 " <<< "$geometry"
    grep -q "Geometry: $6$" <<< "$geometry"
}
next_notch_count() {
    local sid
    xdotool mousemove --window "$id" 194 242 click 1
    sid=$(timeout 4 xdotool search --sync --onlyvisible --name '^Rationgeist settings$' | head -1)
    xdotool mousemove --window "$sid" 246 148 click 1
    xdotool key Down Return Escape
    sleep .3
    grep -x "dialNotches=$1" "$config"
}
# All four corners, opposite corner fixed. Dragging a side only moves.
drag 158 178 638 572 396,300 252x282
next_notch_count 8
drag 10 10 490 404 480,394 168x188
drag 158 10 722 310 480,300 252x282
drag 10 272 574 478 564,300 168x188
drag 4 94 600 394 596,300 168x188
drag 158 178 838 572 596,300 252x282
xdotool windowactivate --sync "$id" key alt+F4
wait "$pid"
USED=20 RESET_AT=$(($(date +%s)+508032)) "$app" &
pid=$!
id=$(findwin)
sleep .5
xdotool getwindowgeometry "$id" | grep '252x282'
xdotool getwindowgeometry "$id" | grep '596,300'
# Restoring eight after restart makes ten the next choice.
next_notch_count 10
# Hover the scaled track, move through the center and leave via the pin button.
xdotool mousemove --window "$id" 126 25
tip=$(timeout 4 xdotool search --sync --onlyvisible --name '^Weekly pace$' | head -1)
xdotool getwindowgeometry "$tip" | grep 'Position: 860,'
xdotool mousemove --window "$id" 126 114
sleep .2
xdotool search --onlyvisible --name '^Weekly pace$' | grep -x "$tip"
xdotool mousemove --window "$id" 126 241
sleep .2
if xdotool search --onlyvisible --name '^Weekly pace$'; then exit 1; fi
xdotool mousemove --window "$id" 126 151
timeout 4 xdotool search --sync --onlyvisible --name '^Weekly pace$'
xdotool mousemove --window "$id" 125 124 click 3
sleep .3
if xdotool search --onlyvisible --name '^Weekly pace$'; then exit 1; fi
xdotool key z
sleep .4
xdotool getwindowgeometry "$id" | grep '168x188'
xdotool windowactivate --sync "$id" key alt+F4
wait "$pid"
sed -i -e 's/^monitor=.*/monitor=unplugged/' -e 's/^dialWidth=.*/dialWidth=3000/' "$config"
"$app" &
pid=$!
id=$(findwin)
sleep .5
xdotool getwindowgeometry "$id" | tee /dev/stderr | grep '915x1024'
xdotool windowactivate --sync "$id" key alt+F4
wait "$pid"
kill "$monitor" || true
wait "$monitor" || true
grep 'Weekly Codex limit reached' "$HOME/notices"
test "$(grep -c 'member=Notify' "$HOME/notices")" = 1
echo "Smoke checks passed"
