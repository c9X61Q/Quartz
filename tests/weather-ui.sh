#!/usr/bin/env bash
# xvfb-run -a bash tests/weather-ui.sh build opengl OUT local|rain|snow|dry [Mellow.zip]
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build}")
backend=${2:?backend}
out=$(realpath -m "${3:?capture dir}")
scenario=${4:?local or server precipitation case}
pack=${5:-}
port=${QUARTZ_TEST_PORT:-25636}
work=$(mktemp -d)
pid= server=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    if [[ $server ]]; then
        printf 'stop\n' >&9
        for _ in {1..60}; do if ! kill -0 "$server" 2>/dev/null; then break; fi; sleep .1; done
        kill "$server" 2>/dev/null || true; wait "$server" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export QUARTZ_QSB=${QUARTZ_QSB:-$root/.local/tools/qsb}
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" QUARTZ_PROFILE_NAME=QuartzWeather QUARTZ_PROFILE_ID=00000000000000000000000000000024
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
if [[ $scenario == local ]]; then
    save="$XDG_DATA_HOME/Quartz/Game/saves/Weather/world.json"
    mkdir -p "$(dirname "$save")"
    cat >"$save" <<'JSON'
{"format":1,"name":"Weather","seed":"91","generator":"flat","commands":true,"mode":1,
 "flying":true,"position":[48.5,4,48.5],"spawn":[48.5,4,48.5],"pitch":5,"yaw":0,
 "dayTime":6000,"doDaylightCycle":false,"doMobSpawning":false,"edits":[]}
JSON
else
    case "$scenario" in rain) biome=1;; snow) biome=12;; dry) biome=2;; *) exit 2;; esac
    printf 'eula=true\n' >"$work/eula.txt"
    cat >"$work/server.properties" <<PROPS
server-ip=127.0.0.1
server-port=$port
online-mode=false
level-type=FLAT
generator-settings=3;minecraft:bedrock,2*minecraft:dirt,minecraft:grass;$biome;
level-seed=231
generate-structures=false
gamemode=1
spawn-protection=0
view-distance=4
difficulty=0
allow-nether=false
PROPS
    mkfifo "$work/console";exec 9<>"$work/console"
    java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
    jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
    (cd "$work"; exec "$java" -Xms192m -Xmx384m -jar "$jar" nogui <&9) >"$out/server.log" 2>&1 &
    server=$!
    for _ in {1..180}; do
        if grep -Fq 'Done (' "$out/server.log"; then break; fi
        kill -0 "$server";sleep .15
    done
    grep -F 'Done (' "$out/server.log"
    printf 'gamerule doMobSpawning false\ngamerule doDaylightCycle false\ntime set 6000\nweather clear 1000\n' >&9
fi
args=("--$backend")
if [[ $pack ]]; then args+=(--shader-pack "$(realpath "$pack")"); fi
"$build/quartz" "${args[@]}" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 25 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .5; }
snap() {
    for _ in {1..8}; do
        if import -window "$win" "$out/$1.png" 2>"$out/capture-error.log"; then return; fi
        kill -0 "$pid";sleep .3
    done
    cat "$out/capture-error.log";return 1
}
weather() {
    if [[ $scenario == local ]]; then
        xdotool key t; sleep .18; xdotool type "/weather $*"; xdotool key Return
    else printf 'weather %s\n' "$*" >&9; fi
}
wait_log() {
    for _ in {1..240}; do
        if grep -Fq "$1" "$out/client.log"; then return; fi
        kill -0 "$pid";sleep .15
    done
    tail -50 "$out/client.log";return 1
}
sleep .7
if [[ $scenario == local ]]; then click 427 235; xdotool key Return
else
    click 427 282; click 427 397; xdotool key ctrl+a
    xdotool type "127.0.0.1:$port"; xdotool key Return
    wait_log 'Java 1.8.9 ready:'
    printf 'tp QuartzWeather 0.5 4 0.5 0 5\n' >&9
fi
wait_log 'Graphics backend:'
if [[ $pack ]]; then wait_log 'OptiFine shader pack applied:'; fi
sleep 1.5
xdotool key F1;sleep .6
snap clear
weather rain 500
sleep 6
snap rain-a
sleep .45
snap rain-b
weather thunder 500
sleep 6
snap thunder
if [[ $scenario == rain ]]; then
    printf 'fill -19 7 -19 19 7 19 minecraft:stone\n' >&9
    for _ in {1..30}; do
        if grep -Eq '[1-9][0-9]* blocks filled' "$out/server.log"; then break; fi
        sleep .15
    done
    grep -E '[1-9][0-9]* blocks filled' "$out/server.log"
    sleep 1.2
    snap roof-a;sleep .45;snap roof-b
    printf 'fill -19 7 -19 19 7 19 minecraft:air\n' >&9
    sleep 1
fi
weather clear 500
sleep 6
snap cleared
grep -iF "Graphics backend: $backend" "$out/client.log"
if grep -Eqi 'rendering without the pack|validation error|failed to bake' "$out/client.log"; then exit 1; fi
if [[ $scenario == local ]]; then
    # Quit through the native pause menu to flush the world and verify the
    # authoritative weather flags and timers were saved.
    xdotool key Escape;sleep .4
    python3 - "$save" <<'PY'
import json,sys
with open(sys.argv[1]) as f: weather=json.load(f)["weather"]
assert not weather["raining"] and not weather["thundering"] and weather["clearTime"]>9800,weather
PY
else
    grep -Ei 'Changing to rainy weather|Changing to rain and thunder|Changing to clear weather' "$out/server.log"
fi
python3 - "$out" "$scenario" "${pack:+mellow}" <<'PY'
from pathlib import Path
import sys
import numpy as np
from PIL import Image
path=Path(sys.argv[1])
def region(name,y0=.28,y1=.68):
    arr=np.asarray(Image.open(path/(name+".png")).convert("RGB"),dtype=float)
    h,w=arr.shape[:2]
    return arr[int(h*y0):int(h*y1),w//4:3*w//4]
def temporal(a,b):
    return np.abs(a-b).mean()
a,b,c,d,e=[region(n) for n in ("clear","rain-a","rain-b","thunder","cleared")]
motion=temporal(b,c)
print(f'Precipitation frame delta: {motion:.4f}; weather and clear luminance: {b.mean():.2f}/{e.mean():.2f}')
if sys.argv[2]=="dry" and not sys.argv[3]:
    assert motion < .1, motion
elif sys.argv[2]!="dry":
    assert motion > .12, motion
if not sys.argv[3]:
    assert d.mean()<b.mean()-3 and e.mean()>b.mean()+8,(d.mean(),b.mean(),e.mean())
    # In snow, le adds new snow layers to the ground. Compare just
    # the sky when checking that precipitation has stopped.
    assert temporal(region("clear",.13,.33),region("cleared",.13,.33))<2.5
if (path/"roof-b.png").is_file():
    indoor=temporal(region("roof-a",.5,.68),region("roof-b",.5,.68))
    print(f'Under roof frame delta: {indoor:.4f}')
    assert indoor<temporal(region("rain-a",.5,.68),region("rain-b",.5,.68))*.25+.10
PY
