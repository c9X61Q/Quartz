#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a bash tests/bucket-ui.sh <build> [output]
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:-$root/build}")
out=$(realpath -m "${2:-$build/bucket-check}")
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
save="$XDG_DATA_HOME/Quartz/Game/saves/Buckets/world.json"
mkdir -p "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
"${CXX:-c++}" -std=c++20 -I "$root/src" -x c++ -o "$XDG_CONFIG_HOME/ids" - <<'CPP'
#include "items.hpp"
#include <iostream>
int main() {
    using namespace Item;
    std::cout << Bucket << ' ' << WaterBucket << ' ' << LavaBucket << ' ' << Water << ' ' << Lava << ' '
              << fromLiquidLevel(false,3) << ' ' << fromLiquidLevel(true,8) << ' ' << fromLiquidLevel(true,1)
              << ' ' << Dandelion << ' ' << Obsidian;
}
CPP
read -r bucket water_bucket lava_bucket water lava flowing falling spread dandelion obsidian <<< "$("$XDG_CONFIG_HOME/ids")"

fixture() {
    python3 - "$save" "$1" "$bucket" "$water_bucket" "$lava_bucket" "$water" "$lava" "$flowing" "$dandelion" <<'PY'
import json, sys
save, case = sys.argv[1:3]
bucket, water_bucket, lava_bucket, water, lava, flowing, dandelion = map(int, sys.argv[3:])
world = dict(format=1, name="Buckets", seed="1", generator="flat", mode=0,
             position=[15.5, 4, 15.5], yaw=0, pitch=0)
items = [[0, 0] for _ in range(36)]
backstop = [15, 5, 20, 3]
if case == "survival" or case == "creative":
    world["edits"] = [[15, 5, 17, flowing], [15, 5, 18, water], [15, 5, 19, lava], backstop]
    items[0] = [bucket, 3]
    if case == "creative":
        world["mode"] = 1
        items[1:3] = [[water_bucket, 1], [lava_bucket, 1]]
    else:
        world["edits"].append([15, 4, 19, dandelion])
elif case == "lava":
    items[0] = [lava_bucket, 1]
    world["edits"] = [backstop]
elif case == "creative-dry":
    world["mode"] = 1
    items[:3] = [[bucket, 3], [water_bucket, 1], [lava_bucket, 1]]
    world["edits"] = [backstop]
elif case == "full":
    items = [[1, 64] for _ in range(36)]
    items[0] = [bucket, 16]
    world["edits"] = [[15, 5, 18, water], backstop]
elif case == "edge":
    items[0] = [lava_bucket, 1]
    world.update(mode=1, flying=True, position=[15.5, 257.5, 15.5], pitch=90,
                 edits=[[15, 255, 15, 3]])
world["inventory"] = items
with open(save, "w") as file:
    json.dump(world, file)
PY
}
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .25; }
open_world() {
    click 427 235; click 269 398
    waitWorldFrame "$win" "$out/$1-before.png"
}
use() { xdotool click 3; sleep .18; }
equip() { xdotool key "$1"; sleep .08; }
leave() {
    xdotool key Escape; sleep .28
    click 427 297
    cp "$save" "$out/$1.json"
}
fixture survival
"$build/quartz" --opengl > "$out/run.log" 2>&1 &
pid=$!
win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .7

open_world survival-pick
use; use
xdotool key e; sleep .35
import -window "$win" "$out/survival-buckets.png"
xdotool key e; sleep .20
leave survival-pick
open_world survival-pour
equip 2; use
xdotool key e; sleep .32
click 320 374; click 282 374
xdotool key e; sleep .20
leave survival-pour

fixture lava
open_world lava-pour
use
leave lava-pour
open_world lava-flow
sleep 3.6
import -window "$win" "$out/lava-flow.png"
leave lava-flow
open_world lava-pick
use
leave lava-pick

fixture creative
open_world creative-pick
use; use
leave creative-pick
open_world creative-water
equip 2; use
leave creative-water
open_world creative-mix
equip 3; use
leave creative-mix

fixture creative-dry
open_world creative-lava
equip 3; use
leave creative-lava

fixture full
open_world full
use
leave full

fixture edge
click 427 235; click 269 398
# The edge fixture shows one block against an otherwise empty sky. Use
# the visible crosshair instead of the usual terrain palette threshold.
for attempt in {1..24}; do
    import -window "$win" "$out/edge-before.png"
    if python3 - "$out/edge-before.png" <<'PY'
from PIL import Image
import sys
with Image.open(sys.argv[1]).convert("RGB") as frame:
    center = frame.getpixel((427, 241))
    sky = frame.getpixel((427, 150))
    sys.exit(not (min(center) >= 240 and sky[2] > sky[0]+50))
PY
    then break; fi
    if ((attempt == 24)); then echo 'Edge frame did not load' >&2; exit 1; fi
    sleep .5
done
use
leave edge

python3 - "$out" "$bucket" "$water_bucket" "$lava_bucket" "$water" "$lava" "$falling" "$spread" "$dandelion" "$obsidian" <<'PY'
import json, sys
from pathlib import Path
from PIL import Image
out = Path(sys.argv[1])
bucket, water_bucket, lava_bucket, water, lava, falling, spread, dandelion, obsidian = map(int, sys.argv[2:])

def load(case):
    w = json.loads((out/(case+".json")).read_text())
    inventory = [stack[:2] for stack in w["inventory"]]
    edits = {tuple(c): b for *c, b in w["edits"]}
    return inventory, edits, w

inv, edits, w = load("survival-pick")
assert inv[:3] == [[bucket, 1], [water_bucket, 1], [lava_bucket, 1]], (inv, edits)
assert (15, 5, 18) not in edits and (15, 5, 19) not in edits, edits
inv, edits, w = load("survival-pour")
assert inv[:2] == [[bucket, 2], [0, 0]] and edits[(15, 5, 19)] == water, (inv, edits)
assert any(drop[0][:2] == [dandelion, 1] for drop in w["drops"]), w["drops"]

inv, edits, w = load("lava-pour")
assert inv[0] == [bucket, 1] and edits[(15, 5, 19)] == lava, (inv, edits)
assert len(w["liquidTicks"]) == 1 and w["liquidTicks"][0][:3] == [15, 5, 19], w
assert 0 < w["liquidTicks"][0][3] <= 30, w
inv, edits, w = load("lava-flow")
assert edits[(15, 4, 19)] == falling and spread <= edits[(16, 4, 19)] <= spread+14, edits
inv, edits, w = load("lava-pick")
assert inv[0] == [lava_bucket, 1] and (15, 5, 19) not in edits, (inv, edits)
assert w["liquidTicks"], w

inv, edits, w = load("creative-pick")
creative_stacks = [[bucket, 3], [water_bucket, 1], [lava_bucket, 1]]
assert inv[:3] == creative_stacks and (15, 5, 18) not in edits and (15, 5, 19) not in edits, (inv, edits)
for case, source in (("creative-water", water), ("creative-lava", lava), ("creative-mix", obsidian)):
    inv, edits, w = load(case)
    assert inv[:3] == creative_stacks and edits[(15, 5, 19)] == source, (case, inv, edits)

inv, edits, w = load("full")
assert inv[0] == [bucket, 15] and (15, 5, 18) not in edits, (inv, edits)
assert [drop[0][:2] for drop in w["drops"]] == [[water_bucket, 1]], w["drops"]
inv, edits, w = load("edge")
assert inv[0] == [lava_bucket, 1] and edits == {(15, 255, 15): 3} and not w["liquidTicks"], w
with Image.open(out/"lava-flow.png") as image:
    colors = image.convert("RGB").crop((260, 155, 630, 405)).getdata()
    assert sum(r > g+65 and g > b+14 for r, g, b in colors) > 300
print("Verified real right-click bucket transactions, survival and creative inventory, edge rejection and saved lava flow")
PY
