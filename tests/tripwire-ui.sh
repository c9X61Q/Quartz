#!/usr/bin/env bash
# xvfb-run -a bash tests/tripwire-ui.sh build opengl OUT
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
save="$XDG_DATA_HOME/Quartz/Game/saves/Tripwire/world.json"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
"${CXX:-c++}" -std=c++20 -I "$root/src" -x c++ -o "$work/ids" - <<'CPP'
#include "items.hpp"
#include <iostream>
int main() {
    using namespace Item;
    std::cout<<String<<' '<<Shears<<' '<<Arrow<<' '<<Stone<<' '<<dispenserState(3)<<' '<<Hook0<<' '<<Tripwire0;
}
CPP
read -r string shears arrow stone emitter hook wire <<< "$("$work/ids")"
python3 - "$save" "$string" "$shears" "$arrow" "$stone" "$emitter" "$hook" "$wire" <<'PY'
import json,sys
save=sys.argv[1]
string,shears,arrow,stone,emitter,hook,wire=map(int,sys.argv[2:])
w=dict(format=1,name="Tripwire",seed="91",generator="flat",mode=0,difficulty=0,doMobSpawning=False,
       position=[48.5,4,47.5],yaw=0,pitch=28.5,
       inventory=[[string,3,0],[shears,1,0]]+[[0,0,0]]*34,
       dispensers=[[44,4,50,[[arrow,6,0]]+[[0,0,0]]*8]],
       edits=[[44,4,50,emitter],[45,4,50,stone],[46,4,50,hook+3],
              [47,4,50,wire],[49,4,50,wire],[50,4,50,hook+1],[51,4,50,stone]]+
             [[44,y,53,stone] for y in range(4,7)])
json.dump(w,open(save,"w"))
PY
"$build/quartz" "--$backend" >"$out/game.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .6
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .32; }
open_world() {
    local seen
    seen=$(grep -c 'Graphics backend:' "$out/game.log" || true)
    click 427 235; xdotool key Return
    for _ in {1..120}; do
        if [[ $(grep -c 'Graphics backend:' "$out/game.log" || true) -gt $seen ]]; then sleep .5; return; fi
        kill -0 "$pid"; sleep .12
    done
    tail -30 "$out/game.log" >&2; return 1
}
save_exit() {
    xdotool key Escape; sleep .25
    click 427 297
    cp "$save" "$out/$1.json"
}
snap() { import -window "$win" "$out/$1.png"; }
open_world
snap before
xdotool click 3; sleep .35
snap attached
save_exit attached
python3 - "$save" "$hook" "$wire" <<'PY'
import json,sys
p,hook,wire=sys.argv[1],int(sys.argv[2]),int(sys.argv[3])
w=json.load(open(p))
assert w["inventory"][0][1]==2,w["inventory"]
for record in [[46,4,50,hook+7],[50,4,50,hook+5],[48,4,50,wire+4]]:
    assert record in w["edits"],w["edits"]
# Spawn over the line on reload to exercise an actual player collider.
w["position"]=[48.5,4,50.5]
json.dump(w,open(p,"w"))
PY
open_world
snap powered
save_exit powered
python3 - "$save" "$arrow" "$emitter" "$hook" "$wire" <<'PY'
import json,sys
p=sys.argv[1]; arrow,emitter,hook,wire=map(int,sys.argv[2:])
w=json.load(open(p))
assert w["dispensers"][0][3][0]==[arrow,5,0],w["dispensers"]
assert [44,4,50,emitter+8] in w["edits"]
assert [46,4,50,hook+15] in w["edits"]
assert [48,4,50,wire+5] in w["edits"]
assert any(t[:4]==[48,4,50,False] for t in w["tripwireTicks"]),w["tripwireTicks"]
assert len(w["arrows"])==1,w["arrows"]
w["position"]=[48.5,4,47.5]
json.dump(w,open(p,"w"))
PY
open_world
sleep .65
save_exit released
python3 - "$out/released.json" "$emitter" "$hook" "$wire" <<'PY'
import json,sys
w=json.load(open(sys.argv[1])); emitter,hook,wire=map(int,sys.argv[2:])
assert [44,4,50,emitter] in w["edits"],w["edits"]
assert [46,4,50,hook+7] in w["edits"]
assert [48,4,50,wire+4] in w["edits"]
assert w["dispensers"][0][3][0][1]==5
PY
open_world
xdotool key 2
xdotool click 1; sleep .75
snap cut
save_exit cut
python3 - "$out/cut.json" "$hook" "$shears" "$string" <<'PY'
import json,sys
w=json.load(open(sys.argv[1])); hook,shears,string=map(int,sys.argv[2:])
assert [46,4,50,hook+3] in w["edits"],w["edits"]
assert not any(b[:3]==[48,4,50] for b in w["edits"])
assert w["inventory"][1]==[shears,1,1],w["inventory"][1]
assert any(d[0]==[string,1,0] for d in w["drops"]),w["drops"]
assert w["dispensers"][0][3][0][1]==5
PY
# Start from the same released line and break it by hand to compare the pulse.
cp "$out/released.json" "$save"
open_world
xdotool key 3
xdotool click 1; sleep .75
save_exit broken
python3 - "$out/broken.json" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
assert w["dispensers"][0][3][0][1]==4,w["dispensers"]
assert len(w["arrows"])==2,w["arrows"]
PY
printf 'Passed %s local tripwire placement, latch, save/reload, scissors and tamper pulse.\n' "$backend"
