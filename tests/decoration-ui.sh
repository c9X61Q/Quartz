#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d) XDG_DATA_HOME
XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
# xvfb-run -a tests/decoration-ui.sh build vulkan
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/decoration-verify/plants-$backend}")
mkdir -p "$out"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -r "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Garden/world.json"
mkdir -p "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
python3 - "$save" <<'PY'
import json,sys
with open(sys.argv[1],"w") as f:
    json.dump(dict(format=1,name="Garden",seed="1",generator="flat",populationVersion=4,mode=1,
                   position=[48.5,4,48.5],yaw=0,pitch=28,inventory=[[223,1]]+[[0,0]]*35),f)
PY
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
launch() {
    "$build/quartz" "--$backend" >> "$out/run.log" 2>&1 &
    pid=$!
    win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
    click 427 235; click 269 398; sleep .8
}
save_quit() {
    xdotool key Escape; sleep .35
    click 427 297
    click 531 404
    wait "$pid"; pid=
}
: > "$out/run.log"
launch
xdotool click 3
sleep .5
save_quit
cp "$save" "$out/planted.json"
python3 - "$save" <<'PY'
import json,sys
p=sys.argv[1]
with open(p) as f: d=json.load(f)
assert sorted(d["edits"])==[[48,4,51,223],[48,5,51,250]],d
d.update(position=[51.5,4,51.5],yaw=90,pitch=0)
with open(p,"w") as f: json.dump(d,f)
PY
launch
import -window "$win" "$out/upper.png"
xdotool click 1
sleep .4
save_quit
python3 - "$save" <<'PY'
import json,sys
with open(sys.argv[1]) as f: d=json.load(f)
assert d["edits"]==[],d
assert d["inventory"][0][:2]==[223,1],d
print("Sunflower placement persisted both halves; mining the upper half removed both")
PY
grep -iF "Graphics backend: $backend" "$out/run.log"
if grep -q 'Invalid texture upload' "$out/run.log"; then exit 1; fi
