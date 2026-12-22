#!/usr/bin/env bash
# Run on an isolated X11 display, e.g. xvfb-run -a tests/render.sh build opengl.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/render-check/$backend}")
mkdir -p "$out"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1
# Lavapipe needs software WSI when Xvfb does not offer DRI3.
if [[ $backend == vulkan ]]; then export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}; fi
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Render/world.json"
mkdir -p "$(dirname "$save")"
snap() { import -window "$win" "$out/$1.png"; }
capture() {
    local where=$1 x=$2 z=$3
    python3 - "$save" "$x" "$z" <<'PY'
import json,sys
p,x,z=sys.argv[1],int(sys.argv[2]),int(sys.argv[3])
with open(p,"w",encoding="utf-8") as file:
    json.dump(dict(format=1,name="Render",seed="1",mode=1,
        position=[x+.5,4,z+.5],yaw=0,pitch=0,
        edits=[[x,5,z+3,6],[x-2,5,z+3,9],[x-1,5,z-3,1]],
        inventory=[[0,0],[1,64],[31,1]]+[[0,0]]*33),file)
PY
    "$build/quartz" --"$backend" >"$out/$where.log" 2>&1 &
    pid=$!
    win=$(timeout 10 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .6
    xdotool mousemove --window "$win" 427 235 click 1
    sleep .3
    xdotool mousemove --window "$win" 275 398 click 1
    sleep 1.1
    snap "$where-brick"
    xdotool key F1
    sleep .25
    snap "$where-brick-unmarked"
    xdotool key F1
    xdotool mousemove_relative -- 180 0
    sleep .35
    snap "$where-gold"
    xdotool key F1
    sleep .25
    snap "$where-gold-unmarked"
    xdotool key F1
    if [[ $where == near ]]; then
        xdotool mousemove_relative -- -180 0
        # Aim higher so the front-facing camera is unobstructed in this fixture.
        xdotool mousemove_relative -- 0 -180
        xdotool key F5 F5
        sleep .35
        snap front-empty
        xdotool key 2
        sleep .3
        snap front-block
        xdotool key 3
        sleep .3
        snap front-sword
    fi
    grep -iF "Graphics backend: ${backend}" "$out/$where.log"
    kill "$pid"; wait "$pid" || true; pid=
}
capture near 48 48
capture far 29999487 -29999489
python3 - "$out" <<'PY'
from pathlib import Path
from PIL import Image
import sys

out = Path(sys.argv[1])
def image(name):
    return Image.open(out / f"{name}.png").convert("RGB")
def edges(marked, unmarked):
    # Exclude the crosshair, HUD, and the bare arm below the two targets.
    w,h = marked.size
    return {(x,y) for y in range(70,330) for x in range(150,825)
            if (abs(x-w//2)>11 or abs(y-h//2)>11)
            and sum(marked.getpixel((x,y)))+25<sum(unmarked.getpixel((x,y)))}

for block in ("brick", "gold"):
    maps = []
    for where in ("near", "far"):
        marked = image(f"{where}-{block}")
        unmarked = image(f"{where}-{block}-unmarked")
        mask = edges(marked, unmarked)
        assert len(mask)>120, (block,where,len(mask))
        # The projected silhouette of the target crosses the screen center.
        # Distant stale outlines elsewhere must not contribute any dark pixels.
        assert all(325<x<545 and 170<y<330 for x,y in mask), (block,where,min(mask),max(mask))
        if block=="brick":
            assert abs(min(x for x,y in mask)-361)<=3
            assert abs(max(x for x,y in mask)-493)<=3
        maps.append(mask)
    assert len(maps[0]&maps[1])/len(maps[0]|maps[1])>.95, (block,[len(m) for m in maps])
    print(f"{block}: {len(maps[0])} outline pixels; near and far masks agree")
for name in ("block","sword"):
    empty,held=image("front-empty"),image(f"front-{name}")
    # Lower half of the avatar, outside the hotbar.
    delta=sum(empty.getpixel((x,y))!=held.getpixel((x,y)) for x in range(300,555) for y in range(160,400))
    assert delta>40, (name,delta)
    print(f"front-view held {name}: {delta} changed pixels")
PY
