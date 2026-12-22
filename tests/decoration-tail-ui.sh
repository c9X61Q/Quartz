#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a tests/decoration-tail-ui.sh build vulkan
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/decoration-tail/ui-$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d) XDG_DATA_HOME
XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Cactus/world.json"
mkdir -p "$out" "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
cat > "$save" <<'JSON'
{"format":1,"name":"Cactus","seed":"1","generator":"flat","mode":1,
 "position":[48.5,4,48.5],"yaw":0,"pitch":22,
 "edits":[[48,3,51,7],[48,4,51,257],[48,5,51,257],[46,4,52,263],[50,4,52,256]]}
JSON
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
launch() {
    "$build/quartz" "--$backend" >> "$out/run.log" 2>&1 &
    pid=$!
    win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
    click 427 235; click 269 398; sleep .8
}
save_quit() {
    xdotool key Escape; sleep .35
    click 427 297; click 531 404
    wait "$pid"; pid=
}
: > "$out/run.log"
launch
snap marked
xdotool key F1; sleep .35; snap unmarked
xdotool key F1; sleep .2
# Pick the cactus straight from the world into the hotbar, and confirm that
# the high tile index works in the held geometry before removing the column.
xdotool click 2; sleep 1.4; snap held
xdotool click 1; sleep .7
save_quit
python3 - "$save" <<'PY'
import json,sys
with open(sys.argv[1]) as f: state=json.load(f)
assert sorted(state["edits"]) == [[46,4,52,263],[48,3,51,7],[50,4,52,256]],state["edits"]
assert state["inventory"][0][:2] == [257,64], state["inventory"][0]
PY
launch
xdotool key F1; sleep .35; snap reopened
save_quit
python3 - "$out" <<'PY'
from pathlib import Path
from PIL import Image
import sys
out = Path(sys.argv[1])
def image(name):
    return Image.open(out/f"{name}.png").convert("RGB")
marked, bare, held, reopened = map(image, ("marked","unmarked","held","reopened"))
w,h = marked.size
x,y = w//2,h//2
# No crosshair in the strip. The darkened pixels must hug the selected
# cactus's outline and must disappear with F1.
assert sum(sum(marked.getpixel((i,j)))+25 < sum(bare.getpixel((i,j)))
           for i in range(x-85,x+85) for j in range(y-85,y+60)
           if abs(i-x)>11 or abs(j-y)>11) > 35
assert sum(bare.getpixel((i,j)) != reopened.getpixel((i,j))
           for i in range(x-50,x+50) for j in range(y-70,y+25)) > 1500
# Holding a cactus adds green pixels in front of the resting empty arm.
def green(pixel):
    r,g,b = pixel
    return g > r+12 and g > b+15
assert sum(green(held.getpixel((i,j))) and not green(marked.getpixel((i,j)))
           for i in range(x+90,w) for j in range(y+20,h-65)) > 150, "missing held cactus texture"
print("Cactus outline, held texture, pick block, column removal and reload verified")
PY
grep -iF "Graphics backend: $backend" "$out/run.log"
if grep -Ei 'Invalid texture upload|Texture bank .* unavailable' "$out/run.log"; then exit 1; fi
