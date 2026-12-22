#!/usr/bin/env bash
# xvfb-run -a bash tests/redstone-components-ui.sh build opengl OUTPUT
set -euo pipefail
build=$(realpath "${1:?build directory}")
backend=${2:?backend}
out=$(realpath -m "${3:?output directory}")
work=$(mktemp -d)
pid=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
save="$XDG_DATA_HOME/Quartz/Game/saves/Components/world.json"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
if [[ ${QUARTZ_TEST_PACK:-} ]]; then
    printf 'pack=%s\n' "$QUARTZ_TEST_PACK" >>"$XDG_CONFIG_HOME/Quartz/Game.conf"
fi
python3 - "$save" <<'PY'
import json,sys
fixture=dict(format=1,name='Components',seed='91',generator='flat',mode=0,difficulty=0,
             doMobSpawning=False,dayTime=6000,doDaylightCycle=False,
             position=[48.5,4,47.5],spawn=[48.5,4,47.5],yaw=0,pitch=28.3,
             inventory=[[i,2,0] for i in (358,359,360)]+[[0,0,0]]*33,
             edits=[[47,4,50,1105],[46,4,50,1203],[45,4,50,1105],[49,4,50,1249],[51,4,50,361]])
with open(sys.argv[1],'w') as f: json.dump(fixture,f)
PY
"$build/quartz" "--$backend" >"$out/game.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
open_world() {
    local seen
    seen=$(grep -c 'Graphics backend:' "$out/game.log" || true)
    click 427 235
    xdotool key Return
    for _ in {1..100}; do
        if [[ $(grep -c 'Graphics backend:' "$out/game.log" || true) -gt $seen ]]; then sleep .55;return;fi
        kill -0 "$pid"
        sleep .12
    done
    tail "$out/game.log" >&2
    return 1
}
save_exit() {
    xdotool key Escape; sleep .35
    click 427 297
    cp "$save" "$out/$1.json"
}
at() {
    python3 - "$save" "$@" <<'PY'
import json,sys
p,x,y,z,yaw,pitch,slot=sys.argv[1:]
with open(p) as f: w=json.load(f)
w.update(position=list(map(float,(x,y,z))),yaw=float(yaw),pitch=float(pitch),slot=int(slot))
with open(p,'w') as f: json.dump(w,f)
PY
}
sleep .65
open_world
xdotool click 3; sleep .25
import -window "$win" "$out/lever-placed.png"
xdotool click 3; sleep .45
import -window "$win" "$out/circuit-on.png"
save_exit on
at 46.5 4 47.5 0 27 1
open_world
for _ in {1..3}; do xdotool click 3; sleep .26; done
import -window "$win" "$out/repeater-four-ticks.png"
save_exit delay
at 49.5 4 47.5 0 28.3 2
open_world
import -window "$win" "$out/torch.png"
xdotool click 1; sleep .35
save_exit broken
at 49.5 4 47.5 0 28.3 2
open_world
xdotool click 3; sleep .43
save_exit torch
python3 - "$out" <<'PY'
import json,sys
from pathlib import Path
out=Path(sys.argv[1])
def read(name):
    w=json.loads((out/(name+'.json')).read_bytes())
    return w, {tuple((x,y,z)): b for x,y,z,b in w['edits']}
w,on=read('on')
assert w['inventory'][0]==[358,1,0],w['inventory'][0]
assert on.get((48,4,50))==1193,on
assert on.get((47,4,50))==1120 and on.get((46,4,50))==1219,on
w,delay=read('delay')
assert delay.get((46,4,50))==1231 and w['inventory'][1]==[359,2,0],delay
_,broken=read('broken')
assert (49,4,50) not in broken,broken
w,torch=read('torch')
assert torch.get((49,4,50))==1249 and w['inventory'][2]==[360,1,0],torch
print('Placed and toggled lever, saved a lit circuit, changed repeater delay, broke and placed a torch.')
PY
grep 'Graphics backend:' "$out/game.log"
