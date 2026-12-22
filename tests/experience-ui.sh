#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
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
save="$XDG_DATA_HOME/Quartz/Game/saves/Experience/world.json"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
printf '%s\n' '[General]' language=en_US guiScale=2 distance=2 bobbing=false particles=2 >"$XDG_CONFIG_HOME/Quartz/Game.conf"
"${CXX:-c++}" -std=c++20 -I "$root/src" -x c++ -o "$work/ids" - <<'CPP'
#include "items.hpp"
#include <iostream>
int main() {
    using namespace Item;
    std::cout << DiamondOre << ' ' << IronPick << ' ' << Furnace << ' ' << Gold;
}
CPP
read -r ore pick furnace gold <<< "$("$work/ids")"
fixture() {
    python3 - "$save" "$1" "$ore" "$pick" "$furnace" "$gold" <<'PY'
import json,sys
p,kind,*ids=sys.argv[1:]
ore,pick,furnace,gold=map(int,ids)
world=dict(format=1,name="Experience",seed="1",generator="flat",mode=0,doMobSpawning=False,
           position=[48.5,4,48.5],spawn=[48.5,4,48.5],yaw=0,pitch=0,
           experience=dict(level=0,total=6,progress=6/7),
           inventory=[[pick,1]]+[[0,0]]*35)
if kind=="mining":
    world["edits"]=[[48,5,51,ore]]
    world["experienceOrbs"]=[[48.5,4,48.5,0,0,0,90,5,1]]
elif kind=="smelting":
    world["edits"]=[[48,5,51,furnace]]
    world["furnaces"]=[[48,5,51,0,0,0,[[0,0],[0,0],[gold,8]]]]
elif kind in ("death","keep"):
    world.update(health=1,playerFire=40,keepInventory=kind=="keep",
                 spawn=[18.5,4,48.5],
                 experience=dict(level=5,total=55,progress=0))
json.dump(world,open(p,"w"))
PY
}
fixture mining
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click "${3:-1}"; sleep .35; }
open_world() { click 427 235; xdotool key Return; waitWorldFrame "$win" "$out/$1.png"; }
leave() { xdotool key Escape; sleep .3; click 427 297; cp "$save" "$out/$1.json"; }
open_world before
xdotool mousedown 1; sleep 1.4; xdotool mouseup 1
sleep 2
import -window "$win" "$out/mining.png"
leave mining
open_world reload
leave reloaded
fixture smelting
open_world furnace
xdotool click 3
sleep .45
xdotool keydown Shift_L
click 498 160
xdotool keyup Shift_L
xdotool key e
sleep 1.1
import -window "$win" "$out/smelting.png"
leave smelting
for kind in death keep; do
    fixture "$kind"
    click 427 235
    xdotool key Return
    sleep 3.5
    import -window "$win" "$out/$kind.png"
    cp "$save" "$out/$kind.json"
    click 427 283
    sleep .45
    leave "$kind-respawn"
done
python3 - "$out" "$gold" <<'PY'
import json,sys
from pathlib import Path
from PIL import Image
out=Path(sys.argv[1])
gold=int(sys.argv[2])
def load(case):return json.loads((out/(case+".json")).read_text())
m=load("mining");r=load("reloaded")
assert not any(c[:3]==[48,5,51] for c in m["edits"]) and m["inventory"][0][2]==1,m["edits"]
for data in (m,r):
    xp=data["experience"]
    assert xp["level"]==1 and 10<=xp["total"]+sum(o[-1] for o in data["experienceOrbs"])<=14,xp
assert (m["experience"]["total"]+sum(o[-1] for o in m["experienceOrbs"])==
        r["experience"]["total"]+sum(o[-1] for o in r["experienceOrbs"]))
s=load("smelting")
assert any(stack[:2]==[gold,8] for stack in s["inventory"]),s["inventory"]
assert s["experience"]["total"]==14 and s["experience"]["level"]==1,s["experience"]
def has_level(case):
    p=Image.open(out/(case+".png")).convert("RGB")
    return (128,255,32) in p.crop((p.width//2-14,p.height-72,p.width//2+14,p.height-57)).getdata()
assert has_level("mining") and has_level("reload") and has_level("smelting"),"XP text not present"
d=load("death");k=load("keep")
assert d["health"]==k["health"]==0,d["health"]
assert d["experience"]["deathTicks"]==k["experience"]["deathTicks"]==20
assert sum(o[-1] for o in d["experienceOrbs"])==35 and not k["experienceOrbs"]
assert d["drops"] and not k["drops"]
d=load("death-respawn");k=load("keep-respawn")
assert d["health"]==k["health"]==20
assert d["experience"]["total"]==0 and k["experience"]["total"]==55
print("Mined diamond ore, gained recipe XP from a real Shift-click, saved/reopened the HUD, and exercised both death rules.")
PY
