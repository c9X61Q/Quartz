#!/usr/bin/env bash
# xvfb-run -a bash tests/sky-and-mining-ui.sh build vulkan /tmp/quartz-sky-vk
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/sky-and-mining/$backend}")
mkdir -p "$out"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb
if [[ $backend == vulkan ]]; then export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}; fi
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
stop() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; pid=; fi
}
trap 'stop; rm -rf "$XDG_CONFIG_HOME"' EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Mining/world.json"
mkdir -p "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
python3 - "$save" <<'PY'
import json, sys
with open(sys.argv[1],"w",encoding="utf-8") as f:
    json.dump(dict(format=1,name="Mining",seed="1",position=[166.5,98,247.5],yaw=0,pitch=0,
        mode=0,dayTime=6000,doDaylightCycle=False,
        edits=[[166,97,247,3],[166,99,250,3]],inventory=[[0,0]]*36),f)
PY
snap() { import -window "$win" "$out/$1.png"; }
capture() {
    local cloud=$1
    cat >"$XDG_CONFIG_HOME/Quartz/Game.conf" <<CONFIG
[General]
language=en_US
guiScale=2
distance=6
clouds=$cloud
bobbing=false
CONFIG
    "$build/quartz" --"$backend" >"$out/$cloud.log" 2>&1 &
    pid=$!
    win=$(timeout 15 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .6
    xdotool mousemove --window "$win" 427 235 click 1
    sleep .4
    xdotool key Return
    sleep 2
    xdotool key F1
    sleep .3
    snap "sky-$cloud"
    if [[ $cloud == 0 ]]; then
        xdotool mousedown 1
        sleep .7
        for n in {1..8}; do snap "hit-$n"; sleep .08; done
        xdotool mouseup 1
    fi
    grep -iF "Graphics backend: $backend" "$out/$cloud.log"
    stop
}
capture 0
capture 1
capture 2
python3 - "$out" <<'PY'
from pathlib import Path
from PIL import Image
import sys

out = Path(sys.argv[1])
def read(name):
    return Image.open(out/(name+".png")).convert("RGB")

off = read("sky-0")
w,h = off.size
sky = (0,0,w,160)
def pixels(im):
    return list(im.get_flattened_data() if hasattr(im,"get_flattened_data") else im.getdata())
base = off.crop(sky)
color = base.getpixel((0,0))
assert base.getcolors() == [(base.width*base.height,color)] and color[2] > color[0]+50, color
for level in (1,2):
    frame = read(f"sky-{level}")
    image = pixels(frame.crop(sky))
    cloud = sum(r>color[0]+15 for r,g,b in image)
    assert 900<cloud<len(image)*.92,(level,cloud)
    if level == 2:
        # Interior of the lower cloud face stays covered on both APIs.
        # Checking only total sky coverage misses depth-pass holes in it.
        inside = pixels(frame.crop((310,47,329,59)))
        assert sum(r>color[0]+15 for r,g,b in inside) > .95*len(inside)
    print(f"cloud mode {level}: {cloud} visible pixels")

# Find the lone block's silhouette. Only count particles against the sky
# outside the block, so the crack overlay is measured independently.
cx,cy=w//2,h//2
samples = [(x,y) for y in range(cy-100,cy+100) for x in range(cx-105,cx+105)]
block = [(x,y) for x,y in samples if off.getpixel((x,y))!=color]
assert 13000 < len(block) < 21000,len(block)
x0,x1=min(x for x,y in block),max(x for x,y in block)
y0,y1=min(y for x,y in block),max(y for x,y in block)
baseline = pixels(off)
# Chips may fall through the bottom of the view on this elevated platform.
allowed = {(x,y) for y in range(y0-38,h) for x in range(x0-38,x1+39)}
chips=[]
cracks=[]
for frame in range(1,9):
    image = pixels(read(f"hit-{frame}"))
    changes = {(i%w,i//w) for i,(a,b) in enumerate(zip(baseline,image)) if a!=b}
    assert changes<=allowed, (frame,len(changes-allowed),"sprite escaped the struck block")
    chips.append(sum(off.getpixel(p)==color for p in changes))
    cracks.append(sum(off.getpixel(p)!=color for p in changes))
assert 10 < max(chips) < 1800, chips
assert max(cracks)>30,cracks
print(f"mining: up to {max(chips)} chip pixels outside the block; crack overlay stays on the block")
PY
