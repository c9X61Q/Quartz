#!/usr/bin/env bash
set -euo pipefail
# Run with xvfb-run and Mesa, or a dedicated X11 display.
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
out=$(realpath -m "${2:-$build/client-check}")
backend=${3:-opengl}
mkdir -p "$out"
export LC_ALL=C.UTF-8
export QT_QPA_PLATFORM=xcb
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
export LIBGL_ALWAYS_SOFTWARE=1
pid=
cleanup() {
    if [[ -n "$pid" ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
sandbox="$XDG_DATA_HOME/Quartz/Game"
mkdir -p "$XDG_DATA_HOME"
export QUARTZ_PROFILE_ID=0123456789abcdef0123456789abcdef
export QUARTZ_PROFILE_NAME=QuartzTest
export QUARTZ_PROFILE_SKIN="$XDG_CONFIG_HOME/test-skin.png"
export QUARTZ_PROFILE_SLIM=1
export QUARTZ_PROFILE_CAPE="$XDG_CONFIG_HOME/test-cape.png"
convert -size 64x64 xc:'#ff12b7' -fill '#43ff38' -draw 'rectangle 32,0 63,15' "$QUARTZ_PROFILE_SKIN"
convert -size 64x32 xc:'#08efff' "$QUARTZ_PROFILE_CAPE"
start() {
    "$build/quartz" "--$backend" >>"$out/$backend.log" 2>&1 &
    pid=$!
    win=$(timeout 12 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .6
}
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .25; }
key() { xdotool key "$@"; sleep .3; }
snap() { import -window "$win" "$out/$backend-$1.png"; }
: >"$out/$backend.log"
start
click 322 399
snap options
click 265 185
snap skin-layers
# Leave the cape enabled, but hide the hat. This changes the same 3D player.
click 269 239
key Escape
key Escape
click 427 235
click 565 398
snap create
key ctrl+a
xdotool type 'Quartz test'
click 427 381
snap more
xdotool mousemove --window "$win" 400 138 click 1
xdotool type 'not-a-number'
click 585 219 # Keep the flat fixture used by the movement/render assertions below.
click 262 311
click 426 383
click 267 432
sleep 1.5
key F3
snap debug
key F5
snap third-back
key F5
snap third-front
key F5
key F2
key F1
snap hidden
key F1
xdotool keydown F3 key F4
sleep .35
snap mode-picker
xdotool keyup F3
sleep .4
# New players have empty hotbars. Assign Bricks from the creative catalog.
key e
xdotool mousemove --window "$win" 446 155
key 6
key e
key 6 # Select the slot just populated from the creative catalog.
xdotool mousemove_relative -- 0 91
sleep .3
xdotool click 3
sleep .3
key Escape
click 372 254
snap in-game-options
click 576 184
key Escape
key Escape
snap shader-on
key F4
snap shader-off
key Escape
click 425 297
sleep .4
# Pause layout: save and quit is at h/4+80 (center physical y=300).
state="$sandbox/saves/Quartz test/world.json"
python3 - "$state" <<'PY'
import json, sys
with open(sys.argv[1], encoding="utf-8") as source:
    state=json.load(source)
assert state["name"]=="Quartz test", state
assert state["seed"]=="166763503", state
assert state["generator"]=="flat", state
assert state["commands"] and state["mode"]==1, state
assert state["edits"], state
PY
test -n "$(find "$sandbox/screenshots" -name '*.png' -print -quit)"
cp "$state" "$out/$backend-world.json"
click 535 399
wait "$pid"; pid=
start
click 427 235
click 272 398
sleep 1
key F3
snap reopened
grep -Fq 'Graphics backend:' "$out/$backend.log"
# Confirm the profile PNG was drawn in each backend.
python3 - "$out/$backend-third-front.png" "$out/$backend-third-back.png" <<'PYTEST'
from PIL import Image
import sys
def count(path, predicate):
    image=Image.open(path).convert("RGB")
    return sum(predicate(*color) for color in image.get_flattened_data()) if hasattr(image,"get_flattened_data") else sum(
        predicate(*color) for color in image.getdata())
# Entity lighting changes brightness by face while preserving the test hues.
assert count(sys.argv[1], lambda r,g,b: r>90 and g<r*.13 and .66*r<b<.78*r)>50
assert count(sys.argv[2], lambda r,g,b: b>90 and r<b*.1 and .89*b<g<.98*b)>50
PYTEST
grep -Fq 'layer0=false' "$XDG_CONFIG_HOME/Quartz/Game.conf"
test "$(compare -metric AE "$out/$backend-shader-on.png" "$out/$backend-shader-off.png" null: 2>&1 || true)" -gt 10000
test "$(compare -metric AE "$out/$backend-third-front.png" "$out/$backend-third-back.png" null: 2>&1 || true)" -gt 1000
