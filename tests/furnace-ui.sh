#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a -s '-screen 0 1280x720x24' bash tests/furnace-ui.sh <build> [artifacts]
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:-$root/build}")
out=$(realpath -m "${2:-$build/furnace-check}")
mkdir -p "$out"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Smelting/world.json"
mkdir -p "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
"${CXX:-c++}" -std=c++20 -I "$root/src" -x c++ -o "$XDG_CONFIG_HOME/ids" - <<'CPP'
#include "items.hpp"
#include <iostream>
int main() {
    using namespace Item;
    std::cout << Cobble << ' ' << Table << ' ' << IronOre << ' ' << Coal << ' '
              << Iron << ' ' << Furnace << ' ' << furnaceState(0,true);
}
CPP
read -r cobble table iron_ore coal iron furnace lit_furnace <<< "$("$XDG_CONFIG_HOME/ids")"
python3 - "$save" "$cobble" "$table" "$iron_ore" "$coal" <<'PY'
import json,sys
save=sys.argv[1]
cobble,table,iron_ore,coal=map(int,sys.argv[2:])
world=dict(format=1,name="Smelting",seed="1",generator="flat",mode=0,
           position=[48.5,4,48.5],yaw=0,pitch=0,edits=[[48,5,51,table]],
           inventory=[[cobble,8],[iron_ore,1],[coal,1]]+[[0,0]]*33)
with open(save,"w") as file: json.dump(world,file)
PY
click() { xdotool mousemove --window "$win" "$1" "$2" click "${3:-1}"; sleep .25; }
shiftclick() { xdotool keydown Shift_L; click "$1" "$2"; xdotool keyup Shift_L; }
key() { xdotool key "$@"; sleep .32; }
use() { xdotool click 3; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
open_world() { click 427 235; click 269 398; waitWorldFrame "$win" "$out/$1.png"; }
leave() { key Escape; click 427 297; cp "$save" "$out/$1.json"; }

"$build/quartz" --opengl >"$out/run.log" 2>&1 &
pid=$!
win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .75
open_world initial
use
click 282 374
xdotool mousemove --window "$win" 326 124 mousedown 3
for xy in '362 124' '398 124' '398 160' '398 196' '362 196' '326 196' '326 160'; do
    read -r x y <<< "$xy"
    xdotool mousemove --window "$win" "$x" "$y"
    sleep .08
done
xdotool mouseup 3
sleep .25
snap furnace-recipe
xdotool mousemove --window "$win" 514 160
key 1
key e
xdotool keydown Shift_L; sleep .20
use
xdotool keyup Shift_L
snap placed
use
shiftclick 318 374
shiftclick 354 374
sleep 1
snap burning
key e
leave halfway

open_world resumed
use
sleep 11
snap cooked
shiftclick 498 160
key e
leave collected

python3 - "$out" "$furnace" "$lit_furnace" "$table" "$iron" "$iron_ore" <<'PY'
import json,sys
from pathlib import Path
from PIL import Image,ImageChops
out=Path(sys.argv[1])
furnace,lit,table,iron,ore=map(int,sys.argv[2:])
def check(case):
    data=json.loads((out/(case+".json")).read_text())
    blocks={tuple(c):b for *c,b in data["edits"]}
    assert blocks[(48,5,51)]==table,blocks
    assert blocks[(48,5,50)]==lit,blocks
    assert len(data["furnaces"])==1,data["furnaces"]
    assert data["furnaces"][0][:3]==[48,5,50],data["furnaces"]
    assert 0<data["furnaces"][0][3]<1600 and data["furnaces"][0][4]==1600,data["furnaces"]
    assert not data["drops"],data["drops"]
    return data,data["furnaces"][0]
saved,state=check("halfway")
assert 0<state[5]<200 and state[6]==[[ore,1,0],[0,0,0],[0,0,0]],state
assert all(not s[1] for s in saved["inventory"]),saved["inventory"]
saved,state=check("collected")
assert state[5]==0 and all(not s[1] for s in state[6]),state
assert saved["inventory"][8][:2]==[iron,1],saved["inventory"]
def panel(name): return Image.open(out/(name+".png")).convert("RGB").crop((357,105,525,220))
assert ImageChops.difference(panel("burning"),panel("cooked")).getbbox()
print("Crafted and placed a furnace, inserted ore and coal, resumed saved cook progress, and shift-collected iron")
PY
