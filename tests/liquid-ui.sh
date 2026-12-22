#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a tests/liquid-ui.sh build opengl|vulkan [output] [edited|spring|mix]
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/springs/ui-$backend}")
scene=${4:-edited}
[[ $scene == edited || $scene == spring || $scene == mix ]]
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d) XDG_DATA_HOME
XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Liquids/world.json"
mkdir -p "$out" "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
if [[ $scene == mix ]]; then
    cat > "$save" <<'JSON'
{"format":1,"name":"Liquids","seed":"1","generator":"flat","mode":1,
 "position":[48.5,4,48.5],"yaw":0,"pitch":0,"dayTime":6000,"doDaylightCycle":false,
 "edits":[[48,5,53,185],[49,5,53,184]], "liquidTicks":[[48,5,53,60]]}
JSON
elif [[ $scene == spring ]]; then
    # A surface spring from the 0 amplified 450 377 WorldServer fixture.
    # The save positions the camera but supplies no terrain edits.
    cat > "$save" <<'JSON'
{"format":1,"name":"Liquids","seed":"0","generator":"amplified","populationVersion":6,"mode":1,
 "spawn":[7188.25,72,6036.5],"position":[7188.25,72,6036.5],"yaw":-90,"pitch":24,"flying":true,"edits":[]}
JSON
else
    cat > "$save" <<'JSON'
{"format":1,"name":"Liquids","seed":"1","generator":"flat","mode":1,
 "position":[48.5,4,48.5],"yaw":0,"pitch":20,
 "edits":[[47,5,52,184],[47,4,52,1031],[46,4,52,1025],[48,4,52,1027],
          [49,5,52,185],[49,4,52,1046],[50,4,52,1040],[51,4,52,1044]]}
JSON
fi
cp "$save" "$out/input.json"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
: > "$out/run.log"
for image in loaded reopened; do
    "$build/quartz" "--$backend" >> "$out/run.log" 2>&1 &
    pid=$!
    win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
    click 427 235; click 269 398
    waitWorldFrame "$win" "$out/$image.png"
    xdotool key F1; sleep .35
    waitWorldFrame "$win" "$out/$image.png"
    if [[ $scene == mix && $image == loaded ]]; then
        for n in {0..21}; do
            import -window "$win" "$out/mix-$n.png"
            sleep .17
        done
    fi
    xdotool key Escape; sleep .35
    click 427 297; click 531 404
    wait "$pid"; pid=
done
python3 - "$out" "$save" "$scene" <<'PY'
from pathlib import Path
from PIL import Image
import json, sys
out = Path(sys.argv[1])
expected = json.loads((out/"input.json").read_text())
actual = json.loads(Path(sys.argv[2]).read_text())
spring = sys.argv[3] == "spring"
if sys.argv[3] == "mix":
    assert [48,5,53,286] in actual["edits"] and actual["liquidTicks"]==[], actual
    def smoke(path):
        image=Image.open(path).convert("RGB")
        w,h=image.size
        # Inspect the sky above the former lava, away from the obsidian,
        # crosshair, ground and the hand. Lava particles are not neutral.
        crop=image.crop((w//2-30,h//3-24,w//2+95,h//2-21))
        return sum(max(rgb)-min(rgb)<=3 and max(rgb)<85 for rgb in crop.getdata())
    samples=[smoke(path) for path in out.glob("mix-*.png")]
    assert max(samples)>300 and smoke(out/"reopened.png")<30,samples
    print(f"Verified cooling lava, the smoke burst ({max(samples)} pixels), and obsidian after reopening.")
    raise SystemExit(0)
assert sorted(actual["edits"]) == sorted(expected["edits"]), actual["edits"]
if spring:
    for key in ("seed", "generator", "populationVersion", "position"):
        assert actual[key] == expected[key], (key, actual[key])
for name in ("loaded", "reopened"):
    image = Image.open(out/(name+".png")).convert("RGB")
    w, h = image.size
    colors = list(image.crop((w//2-235,h//2-35,w//2+235,h//2+190)).getdata())
    blue = sum(b > r+60 and b > g+60 for r,g,b in colors)
    orange = sum(r > g+65 and g > b+14 for r,g,b in colors)
    assert blue > 800 and (spring or orange > 800), (name, blue, orange)
print("Generated spring is visible before and after reopening without terrain edits" if spring else
      "Falling water and lava retain their states, textures and visibility after reopening")
PY
grep -iF "Graphics backend: $backend" "$out/run.log"
if grep -Ei 'Invalid texture upload|Texture bank .* unavailable' "$out/run.log"; then exit 1; fi
