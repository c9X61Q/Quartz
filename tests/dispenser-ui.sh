#!/usr/bin/env bash
# xvfb-run -a bash tests/dispenser-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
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
export XDG_DATA_HOME="$work/data" XDG_CONFIG_HOME="$work/config"
save="$XDG_DATA_HOME/Quartz/Game/saves/Dispenser/world.json"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
"${CXX:-c++}" -std=c++20 -I "$root/src" -x c++ -o "$work/ids" - <<'CPP'
#include "items.hpp"
#include <iostream>
int main() {
    using namespace Item;
    std::cout<< Dispenser <<' '<< Arrow <<' '<< dispenserState(2) <<' '<< dispenserState(5)
             <<' '<< StonePressurePlate <<' '<< WaterBucket <<' '<< Bucket <<' '<< Stone <<' '<< DiamondPick;
}
CPP
read -r dispenser arrow north east plate water_bucket bucket stone diamond_pick <<< "$("$work/ids")"
python3 - "$save" "$arrow" "$north" "$plate" "$stone" <<'PY'
import json,sys
save,arrow,north,plate,stone=sys.argv[1:]
arrow,north,plate,stone=map(int,(arrow,north,plate,stone))
w=dict(format=1,name='Dispenser',seed='91',generator='flat',mode=0,difficulty=0,
       doMobSpawning=False,position=[48.5,4,47.5],yaw=0,pitch=20,
       inventory=[[arrow,3,0]]+[[0,0,0]]*35,
       edits=[[48,4,50,north],[49,4,50,plate]]+[[x,y,45,stone] for x in range(44,53) for y in range(4,8)])
json.dump(w,open(save,'w'))
PY
"$build/quartz" "--$backend" >"$out/game.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .32; }
open_world() {
    local seen
    seen=$(grep -c 'Graphics backend:' "$out/game.log" || true)
    click 427 235; xdotool key Return
    for _ in {1..120}; do
        if [[ $(grep -c 'Graphics backend:' "$out/game.log" || true) -gt $seen ]]; then
            sleep .4; return
        fi
        kill -0 "$pid"; sleep .12
    done
    tail -30 "$out/game.log" >&2; return 1
}
save_exit() {
    xdotool key Escape; sleep .35
    click 427 297
    cp "$save" "$out/$1.json"
}
snap() { import -window "$win" "$out/$1.png"; }
open_world
xdotool click 3; sleep .35
xdotool keydown Shift_L
click 283 374
xdotool keyup Shift_L
snap loaded
xdotool key e; sleep .3
save_exit loaded
python3 - "$save" "$arrow" <<'PY'
import json,sys
p,arrow=sys.argv[1:]
w=json.load(open(p)); assert w['inventory'][0][1]==0,w['inventory']
assert w['dispensers'][0][3][0]==[int(arrow),3,0],w['dispensers']
w.update(position=[49.5,4,50.5],yaw=90,pitch=25)
json.dump(w,open(p,'w'))
PY
open_world
sleep .6
snap powered
save_exit powered
python3 - "$save" "$arrow" "$north" <<'PY'
import json,sys
p,arrow,north=sys.argv[1:]
w=json.load(open(p))
assert w['dispensers'][0][3][0]==[int(arrow),2,0],w['dispensers']
assert len(w['arrows'])==1,w['arrows']
assert [48,4,50,int(north)+8] in w['edits'],w['edits']
assert not w['dispenserTicks'],w['dispenserTicks']
# Resume a tick which was saved after its power source was removed.
w.update(position=[48.5,4,47.5],yaw=0,pitch=20,dispenserTicks=[[48,4,50,3]])
w['edits']=[b for b in w['edits'] if b[:3]!=[49,4,50]]
w['edits']=[[48,4,50,int(north)] if b[:3]==[48,4,50] else b for b in w['edits']]
json.dump(w,open(p,'w'))
PY
open_world
save_exit resumed
python3 - "$save" "$arrow" "$east" "$water_bucket" <<'PY'
import json,sys
p,arrow,east,water=sys.argv[1:]
w=json.load(open(p))
assert w['dispensers'][0][3][0]==[int(arrow),1,0],w['dispensers']
assert not w['dispenserTicks'],w['dispenserTicks']
w['dispensers'][0][3][0]=[int(water),1,0]
w['edits']=[[48,4,50,int(east)] if b[:3]==[48,4,50] else b for b in w['edits']]
w['dispenserTicks']=[[48,4,50,1]]
json.dump(w,open(p,'w'))
PY
open_world
snap poured
save_exit poured
python3 - "$save" "$bucket" <<'PY'
import json,sys
p,bucket=sys.argv[1:];w=json.load(open(p))
assert w['dispensers'][0][3][0]==[int(bucket),1,0],w['dispensers']
assert any(b[:3]==[49,4,50] and b[3] for b in w['edits']),w['edits']
w['dispenserTicks']=[[48,4,50,1]]
json.dump(w,open(p,'w'))
PY
open_world
save_exit collected
python3 - "$out/collected.json" "$water_bucket" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
assert w['dispensers'][0][3][0]==[int(sys.argv[2]),1,0],w['dispensers']
assert not w['dispenserTicks']
PY
python3 - "$out/loaded.json" "$save" "$diamond_pick" <<'PY'
import json,sys
fixture,save,pick=sys.argv[1:]
w=json.load(open(fixture));w['inventory'][0]=[int(pick),1,0]
json.dump(w,open(save,'w'))
PY
open_world
xdotool mousedown 1; sleep 1.3; xdotool mouseup 1
snap mined
save_exit mined
python3 - "$out/mined.json" "$arrow" "$dispenser" "$diamond_pick" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]));arrow,dispenser,pick=map(int,sys.argv[2:])
assert not w['dispensers'],w['dispensers']
assert all(b[:3]!=[48,4,50] or b[3]==0 for b in w['edits']),w['edits']
stacks=w['inventory']+[d[0] for d in w['drops']]
assert sum(s[1] for s in stacks if s[0]==arrow)==3,stacks
assert sum(s[1] for s in stacks if s[0]==dispenser)==1,stacks
assert w['inventory'][0]==[pick,1,1],w['inventory'][0]
PY
grep -iF "Graphics backend: $backend" "$out/game.log"
printf '%s\n' 'Shift transfer, one shot under steady power, pending shot after reload, buckets, and mining with inventory drops passed.'
