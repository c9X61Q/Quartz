#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a tests/compact-hand-ui.sh build vulkan
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
dir=$(realpath -m "${3:-$build/compact-hand-check/$backend}")
mkdir -p "$dir"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME=$XDG_CONFIG_HOME/data
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Hand/world.json"
conf="$XDG_CONFIG_HOME/Quartz/Game.conf"
mkdir -p "$(dirname "$save")" "$(dirname "$conf")"
cat > "$conf" <<'CONF'
[General]
language=zh_CN
guiScale=2
bobbing=false
CONF
python3 - "$save" <<'FIXTURE'
import json,sys
with open(sys.argv[1],"w",encoding="utf-8") as f:
    json.dump(dict(format=1,name="Hand",seed="1",mode=0,difficulty=0,
        position=[48.5,4,48.5],yaw=0,pitch=0,edits=[],
        inventory=[[1,64],[31,1],[33,3],[113,1]]+[[0,0]]*32),f)
FIXTURE
launch() {
    "$build/quartz" --"$backend" >"$dir/$1.log" 2>&1 &
    pid=$!
    win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .8
}
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .28; }
key() { xdotool key "$@"; sleep .4; }
snap() { import -window "$win" "$dir/$1.png"; }
open_world() { click 427 235; click 269 398; sleep 1.1; }
video() { click 267 279; }
toggle() { click 267 172; xdotool mousemove --window "$win" 430 395; sleep .3; }
views() {
    local state=$1
    key 2; sleep 1.7; snap "$state-sword"
    key F1; snap "$state-background"; key F1
    key F5 F5; snap "$state-front"; key F5
    key e
    xdotool mousemove --window "$win" 420 210
    sleep .3
    snap "$state-inventory"
    key e
    key 1; sleep 1.7; snap "$state-grass"
    key 3; sleep 1.7; snap "$state-apple"
    key 4; sleep 1.7; snap "$state-table"
    key 5; sleep 1.7; snap "$state-empty"
}
launch first
click 350 404
video
snap default-menu
key Escape Escape
open_world
views default
key Escape
click 350 250
video
toggle
snap compact-menu
key Escape Escape Escape
views compact
key Escape
click 427 298
click 536 404
wait "$pid"; pid=
grep -qx 'compactHeldItems=true' "$conf"
launch restart
open_world
key 2; sleep 1.7; snap restart-sword
key Escape
click 350 250
video
toggle
key Escape Escape Escape
sleep .5
snap restored-sword
grep -iF "Graphics backend: $backend" "$dir/"*.log
python3 - "$dir" <<'PY'
from pathlib import Path
from PIL import Image, ImageChops
import sys
out=Path(sys.argv[1])
def read(name):
    return Image.open(out/f"{name}.png").convert("RGB")
def delta(a,b):
    return sum(1 for pixel in ImageChops.difference(a,b).get_flattened_data() if pixel!=(0,0,0))
for name in ("grass","table","empty"):
    changed=delta(read(f"default-{name}"),read(f"compact-{name}"))
    assert changed==0,(name,changed)
    print(f"{name}: unchanged")
w,h=read("default-sword").size
panel=(w//2-175,h//2-166,w//2+175,h//2+164)
assert delta(read("default-inventory").crop(panel),read("compact-inventory").crop(panel))==0
print("inventory panel and player preview: unchanged")
def sword_pixels(state):
    img=read(state+"-front").crop((w//2-50,h//2+44,w//2-23,h//2+105))
    return {(x,y) for y in range(img.height) for x in range(img.width)
            if (rgb:=img.getpixel((x,y)))[0]<45 and rgb[1]>rgb[0]+8 and .78*rgb[1]<rgb[2]<rgb[1]}
frontA=sword_pixels("default")
frontB=sword_pixels("compact")
assert len(frontA)>100 and len(frontB)>100
assert len(frontA&frontB)/len(frontA|frontB)>.8,(len(frontA),len(frontB))
print(f"front sword silhouette: {len(frontA)} vs {len(frontB)} pixels under idle animation")
roi=(w//2+192,h//2,w,h)
for name in ("sword","apple"):
    orig=read(f"default-{name}").crop(roi)
    compact=read(f"compact-{name}").crop(roi)
    background=read("default-background").crop(roi)
    a,b=delta(orig,background),delta(compact,background)
    assert 40<b<a*.7,(name,a,b)
    assert delta(read(f"default-{name}").crop((w//2-184,h-45,w//2+184,h)),
                 read(f"compact-{name}").crop((w//2-184,h-45,w//2+184,h)))==0
    print(f"{name}: {a} → {b} visible model pixels; hotbar unchanged")
assert delta(read("compact-sword"),read("restart-sword"))==0
assert delta(read("default-sword"),read("restored-sword"))==0
print("Restart retained compact mode; switching it off restored the default frame.")
PY
