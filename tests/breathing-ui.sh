#!/usr/bin/env bash
# xvfb-run -a bash tests/breathing-ui.sh build opengl OUT [local|server]
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/breathing/$backend}")
mode=${4:-local}
[[ $mode == local || $mode == server ]]
pack=${5:-}
[[ ! $pack || -f $pack ]]
work=$(mktemp -d)
pid= server=
command_server() { printf '%s\n' "$*" >&9; }
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    if [[ $server ]] && kill -0 "$server" 2>/dev/null; then
        command_server stop || true
        for _ in {1..25}; do
            if ! kill -0 "$server" 2>/dev/null; then break; fi
            sleep .15
        done
        kill "$server" 2>/dev/null || true
        wait "$server" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" QUARTZ_PROFILE_NAME=QuartzBreath
export QUARTZ_PROFILE_ID=00000000000000000000000000000002
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
start() {
    local args=("--$backend")
    if [[ $pack ]]; then
        args+=(--shader-pack "$pack")
        export QUARTZ_QSB=${QUARTZ_QSB:-$root/.local/tools/qsb}
    fi
    "$build/quartz" "${args[@]}" >"$out/client.log" 2>&1 &
    pid=$!
    win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
}
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
expect() {
    local log=$1 phrase=$2
    for _ in {1..150}; do
        if grep -Fq "$phrase" "$log"; then return; fi
        sleep .15
    done
    tail -30 "$log" >&2
    echo "Missing: $phrase" >&2
    return 1
}
if [[ $mode == local ]]; then
    save="$XDG_DATA_HOME/Quartz/Game/saves/Breath/world.json"
    mkdir -p "$(dirname "$save")"
    python3 - "$save" <<'PY'
import json, pathlib, sys
file = pathlib.Path(sys.argv[1])
edits = [[x,y,z,184 if 47<=x<=49 and 47<=z<=49 else 3]
         for x in range(46,51) for y in range(4,7) for z in range(46,51)]
file.write_text(json.dumps(dict(format=1,name="Breath",seed="91",generator="flat",mode=0,difficulty=2,
    position=[48.5,4,48.5],spawn=[50.5,4,50.5],yaw=0,pitch=-12,food=17,
    dayTime=6000,doDaylightCycle=False,doMobSpawning=False,playerAir=150,
    armor=[[i,1,0] for i in range(144,148)],edits=edits)))
PY
    start
    openWorld() {
        local seen
        seen=$(grep -c 'Graphics backend:' "$out/client.log" || true)
        click 427 235
        xdotool key Return
        for _ in {1..80}; do
            if [[ $(grep -c 'Graphics backend:' "$out/client.log" || true) -gt $seen ]]; then sleep .4; return; fi
            sleep .15
        done
        echo "Timed out opening the breathing fixture" >&2
        return 1
    }
    saveAndExit() {
        xdotool key Escape; sleep .4
        click 427 297
        cp "$save" "$out/$1.json"
    }
    openWorld; snap held; saveAndExit held
    openWorld; snap reopened; saveAndExit reopened
    python3 - "$save" "$out" <<'PY'
import json, pathlib, sys
save,out = map(pathlib.Path,sys.argv[1:])
a,b = [json.loads((out/(name+".json")).read_text()) for name in ("held","reopened")]
assert 0<b["playerAir"]<a["playerAir"]<150 and a["health"]==b["health"]==20,(a,b)
assert [row[:3] for row in b["armor"]]==[[i,1,0] for i in range(144,148)],b["armor"]
b["playerAir"]=-15
save.write_text(json.dumps(b))
PY
    openWorld; sleep .7; snap drowned; saveAndExit drowned
    openWorld
    xdotool keydown space; sleep 2.8; xdotool keyup space
    snap surfaced; saveAndExit surfaced
    python3 - "$out" <<'PY'
import json, pathlib, sys
p=pathlib.Path(sys.argv[1])
drowned,surfaced = [json.loads((p/(n+".json")).read_text()) for n in ("drowned","surfaced")]
assert 0<drowned["health"]<=18 and drowned["health"]%2==0,drowned
assert surfaced["playerAir"]==300 and surfaced["position"][1]+1.62>=7,surfaced
for saved in (drowned,surfaced):
    assert [row[:3] for row in saved["armor"]]==[[i,1,0] for i in range(144,148)],saved["armor"]
PY
else
    port=${QUARTZ_TEST_PORT:-25627}
    [[ $port != 25565 ]]
    jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
    java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
    cat >"$work/server.properties" <<EOF_SERVER
server-ip=127.0.0.1
server-port=$port
online-mode=false
level-type=FLAT
generate-structures=false
gamemode=0
spawn-protection=0
view-distance=4
difficulty=2
EOF_SERVER
    printf '%s\n' eula=true >"$work/eula.txt"
    mkfifo "$work/console"
    exec 9<> "$work/console"
    (cd "$work"; exec "$java" -Xms192M -Xmx384M -jar "$jar" nogui <&9) >"$out/server.log" 2>&1 &
    server=$!
    expect "$out/server.log" 'Starting minecraft server version 1.8.9'
    expect "$out/server.log" 'Done ('
    command_server 'gamerule doMobSpawning false'
    command_server 'gamerule naturalRegeneration false'
    command_server 'gamerule doDaylightCycle false'
    start
    click 427 282; click 427 397
    xdotool key ctrl+a
    xdotool type "127.0.0.1:$port"
    xdotool key Return
    expect "$out/server.log" 'QuartzBreath joined the game'
    expect "$out/client.log" 'Java 1.8.9 ready:'
    command_server 'tp QuartzBreath 0.5 4 0.5 0 0'
    sleep 1
    command_server 'fill -1 190 -1 1 193 1 minecraft:water'
    expect "$out/server.log" '36 blocks filled'
    command_server 'effect QuartzBreath 13 60 0 true'
    command_server 'tp QuartzBreath 0.5 190 0.5 0 0'
    sleep 1.5; snap protected
    command_server 'effect QuartzBreath clear'
    sleep .5; snap water
    sleep 5.5; snap depleted
    for _ in {1..60}; do
        command_server 'testfor QuartzBreath {HealF:18.0f}'
        if grep -Fq 'Found QuartzBreath' "$out/server.log"; then break; fi
        sleep .24
    done
    expect "$out/server.log" 'Found QuartzBreath'
    snap drowned
    command_server 'tp QuartzBreath 3.5 4 1.5 0 0'
    sleep 1.15; snap surfaced
    command_server 'tp QuartzBreath 0.5 190 0.5 0 0'
    sleep .55; snap refilled
fi
python3 - "$out" "$mode" "${pack:+mellow}" <<'PY'
from pathlib import Path
from PIL import Image
import sys
out = Path(sys.argv[1])
def intact(name):
    im = Image.open(out/(name+".png")).convert("RGB")
    w,h = im.size
    # avo / gui/icons.png: the three light-blue highlights belong only
    # to a full air bubble. Count slots using the vanilla HUD anchors.
    return sum(any(im.getpixel((x+u,h-98+v)) == (209,235,255)
                   for u in range(16) for v in range(18))
               for x in (2*(w//4+82-i*8) for i in range(10)))
assert intact("drowned")==intact("surfaced")==0
if sys.argv[2] == "local":
    assert 1<=intact("reopened")<=intact("held")<=5
else:
    assert intact("protected")==10 and 3<=intact("depleted")<=8 and intact("refilled")==10
    def hearts(name):
        im = Image.open(out/(name+".png")).convert("RGB")
        w,h = im.size
        return sum(any(im.getpixel((x+u,h-78+v)) == (255,19,19)
                       for u in range(16) for v in range(18))
                   for x in (2*(w//4-91+i*8) for i in range(10)))
    assert hearts("protected")==10 and hearts("surfaced")==9 and hearts("refilled")==9
    if not sys.argv[3]:
        def brightness(name):
            im=Image.open(out/(name+".png")).convert("RGB")
            w,h=im.size
            sample=list(im.crop((w//4,h//5,3*w//4,2*h//5)).getdata())
            return sum(r+g+b for r,g,b in sample)/(3*len(sample))
        protected,water=map(brightness,("protected","water"))
        assert protected>water+8,(protected,water)
        print(f"Server Water Breathing changed average underwater pixel brightness: {water:.1f} → {protected:.1f}")
print("Verified vanilla air bubbles, drowning, and immediate refill after surfacing.")
PY
grep -iF "Graphics backend: $backend" "$out/client.log"
if [[ $pack ]]; then
    grep -F 'OptiFine shader pack applied:' "$out/client.log"
    if grep -Eqi 'rendering without the pack|validation error' "$out/client.log"; then exit 1; fi
fi
