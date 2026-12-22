#!/usr/bin/env bash
# xvfb-run -a bash tests/immersion-ui.sh build opengl|vulkan OUT [Mellow.zip]
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?capture directory}")
pack=${4:-}
work=$(mktemp -d)
pid=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
export QUARTZ_QSB=${QUARTZ_QSB:-$root/.local/tools/qsb}
save="$XDG_DATA_HOME/Quartz/Game/saves/Immersion/world.json"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
python3 - "$save" <<'PY'
import json, pathlib, sys
file=pathlib.Path(sys.argv[1])
# Flat source surface. The overhead patch is exclusively air in third
# person above the water, and a distant wall gives fog something to occlude.
edits=[[x,y,z,184] for x in range(40,57) for z in range(34,68) for y in (4,5,6)]
edits.extend([[x,y,68,4] for x in range(34,64) for y in range(4,11)])
file.write_text(json.dumps(dict(format=1,name="Immersion",seed="91",generator="flat",
    mode=1,flying=True,position=[48.5,4.25,48.5],spawn=[48.5,4.25,48.5],yaw=0,pitch=0,
    dayTime=6000,doDaylightCycle=False,doMobSpawning=False,edits=edits)))
PY
args=("--$backend")
if [[ $pack ]]; then args+=(--shader-pack "$(realpath "$pack")"); fi
"$build/quartz" "${args[@]}" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .7
xdotool mousemove --window "$win" 427 235 click 1
sleep .4
xdotool key Return
expected='Graphics backend:'
if [[ $pack ]]; then expected='OptiFine shader pack applied:'; fi
for _ in {1..250}; do
    if grep -Fq "$expected" "$out/client.log"; then break; fi
    kill -0 "$pid"
    sleep .15
done
grep -F "$expected" "$out/client.log"
sleep 1
snap() { import -window "$win" "$out/$1.png"; }
key() { xdotool key "$1"; sleep .65; }
snap hud
key F1; snap first
key F5; snap rear
key F5; snap front
key F5; snap firstAgain
xdotool keydown space; sleep 1.25; xdotool keyup space
sleep .5; snap air
grep -iF "Graphics backend: $backend" "$out/client.log"
if grep -Eqi 'rendering without the pack|validation error' "$out/client.log"; then exit 1; fi
python3 - "$out" "${pack:+mellow}" <<'PY'
import numpy as np
from PIL import Image
from pathlib import Path
import sys
out=Path(sys.argv[1])
images={name:np.asarray(Image.open(out/(name+".png")).convert('RGB'), dtype=float)
        for name in ("hud","first","rear","front","firstAgain","air")}
h,w=images["first"].shape[:2]
def sample(name):
    return images[name][h//8:h//3,w//5:4*w//5]
def blue(name):
    p=sample(name)
    return float(np.mean(p[:,:,2]-p[:,:,0]))
def diff(a,b):
    return float(np.abs(sample(a)-sample(b)).mean())
print("Blue minus red:", {name:round(blue(name),2) for name in images})
print("First-person sample changes:", {name:round(diff("first",name),2) for name in images})
assert diff("first","hud")<6 and diff("first","firstAgain")<8
assert diff("first","rear")>6 and diff("first","front")>6 and diff("first","air")>14
if not sys.argv[2]:
    assert blue("rear")>blue("first")+8 and blue("front")>blue("first")+8
    assert np.mean(sample("air")[:,:,0])>np.mean(sample("first")[:,:,0])+45
print("Verified first-person water texture, F1/F5 and the return to dry rendering.")
PY
