#!/usr/bin/env bash
# Use a disposable X server, a private bus and a container-local release fixture.
set -euo pipefail
cmp -s /usr/bin/curl tests/release-fixture || { echo "Run with packaging/check.sh"; exit 1; }
if [[ ${RG_TEST_DISPLAY:-} != yes ]]; then
    exec dbus-run-session -- xvfb-run -a -s "-screen 0 1440x1024x24" env RG_TEST_DISPLAY=yes "$0"
fi
export HOME="$(mktemp -d)"
trap 'rm -rf "$HOME"' EXIT
export XDG_CONFIG_HOME="$HOME/.config" XDG_RUNTIME_DIR="$HOME/run" PATH="$PWD/tests:$PATH"
mkdir -p -m700 "$XDG_RUNTIME_DIR"
openbox >/dev/null 2>&1 &
sleep .5
export APPIMAGE="$HOME/Test.AppImage"
cp dist/Rationgeist-x86_64.AppImage "$APPIMAGE"
before=$(sha256sum "$APPIMAGE")
echo wrong-digest >"$HOME/case"
build/Rationgeist.AppDir/AppRun &
pid=$!
id=$(timeout 5 xdotool search --sync --onlyvisible --name '^Rationgeist$' | head -1)
sleep 1
test "$(wc -l <"$HOME/requests")" = 1
xdotool mousemove --window "$id" 129 161 click 1
sid=$(timeout 4 xdotool search --sync --onlyvisible --name '^Rationgeist settings$' | head -1)
sleep .5
# The update button sits just above the footer, below the preferences.
height=$(xdotool getwindowgeometry --shell "$sid" | sed -n 's/^HEIGHT=//p')
requests=1
for c in wrong-digest truncated too-large offline wrong-version; do
  echo "$c" >"$HOME/case"
  xdotool mousemove --window "$sid" 261 "$((height - 71))" click 1
  sleep .9
  requests=$((requests+2))
  test "$(wc -l < "$HOME/requests")" -eq "$requests"
  if [[ "$c" == wrong-version ]]; then test -f "$HOME/ran"; else test ! -f "$HOME/ran"; fi
  test "$before" = "$(sha256sum "$APPIMAGE")"
  test ! -e "$HOME/.Test.AppImage.previous"
  test -z "$(find "$HOME" -name '.rationgeist-*' -print -quit)"
  kill -0 "$pid"
  echo "Safely rejected $c"
done
xdotool key Escape
sleep .2
xdotool windowactivate --sync "$id" key alt+F4
wait "$pid"
build/Rationgeist.AppDir/AppRun &
pid=$!
id=$(timeout 5 xdotool search --sync --onlyvisible --name '^Rationgeist$' | head -1)
sleep 1
test "$(wc -l < "$HOME/requests")" -eq "$requests"
echo "No repeated lookup on restart"
xdotool windowactivate --sync "$id" key alt+F4
wait "$pid"
