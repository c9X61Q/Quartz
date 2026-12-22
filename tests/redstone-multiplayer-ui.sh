#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25643 xvfb-run -a bash tests/redstone-multiplayer-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25643}
[[ $port != 25565 ]]
jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
work=$(mktemp -d)
mkdir -p "$out" "$work/config/Quartz"
pid= server=
send() { printf '%s\n' "$*" >&9; }
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    if [[ $server ]] && kill -0 "$server" 2>/dev/null; then
        send stop || true
        for _ in {1..40}; do kill -0 "$server" 2>/dev/null || break; sleep .1; done
        kill "$server" 2>/dev/null || true
        wait "$server" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" QUARTZ_PROFILE_NAME=QuartzCircuit
export QUARTZ_PROFILE_ID=00000000000000000000000000000051
cat >"$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONFIG'
[General]
language=en_US
guiScale=2
distance=2
bobbing=false
particles=0
CONFIG
cat >"$work/server.properties" <<EOF_SERVER
server-ip=127.0.0.1
server-port=$port
online-mode=false
level-type=FLAT
level-seed=231
generate-structures=false
gamemode=1
spawn-protection=0
view-distance=4
difficulty=0
EOF_SERVER
printf '%s\n' eula=true >"$work/eula.txt"
mkfifo "$work/console"
exec 9<>"$work/console"
(cd "$work"; exec "$java" -Xms192M -Xmx384M -jar "$jar" nogui <&9) >"$out/server.log" 2>&1 &
server=$!
expect() {
    local log=$1 needle=$2
    for _ in {1..160}; do
        if grep -Fq -- "$needle" "$log"; then return; fi
        kill -0 "$server" 2>/dev/null
        if [[ $pid ]]; then kill -0 "$pid" 2>/dev/null; fi
        sleep .15
    done
    tail -35 "$log" >&2
    echo "Missing: $needle" >&2
    return 1
}
expect "$out/server.log" 'Done ('
send 'gamerule doMobSpawning false'
send 'gamerule doDaylightCycle false'
send 'gamerule doTileDrops false'
send 'time set 6000'
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
sleep .65
click 427 282
click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"
xdotool key Return
expect "$out/server.log" 'QuartzCircuit joined the game'
expect "$out/client.log" 'Java 1.8.9 ready:'
grep -iF "Graphics backend: $backend" "$out/client.log"
send 'tp QuartzCircuit -16.5 9 -16.5 0 0'
sleep 1
send 'fill -25 189 -24 -11 189 -10 minecraft:bedrock'
send 'setblock -18 190 -16 minecraft:stone_pressure_plate'
send 'setblock -17 190 -16 minecraft:redstone_wire'
send 'setblock -16 190 -16 minecraft:redstone_wire'
send 'tp QuartzCircuit -16.5 190 -18.5 24 34'
sleep 1.2
snap idle
send 'testforblock -17 190 -16 minecraft:redstone_wire 0'
expect "$out/server.log" 'Successfully found the block at -17,190,-16.'
send 'tp QuartzCircuit -17.5 190 -15.5 -90 41'
sleep .75
snap powered
send 'testforblock -18 190 -16 minecraft:stone_pressure_plate 1'
expect "$out/server.log" 'Successfully found the block at -18,190,-16.'
send 'testforblock -16 190 -16 minecraft:redstone_wire 14'
expect "$out/server.log" 'Successfully found the block at -16,190,-16.'
send 'setblock -15 190 -16 minecraft:tnt'
send 'testforblock -15 190 -16 minecraft:air'
expect "$out/server.log" 'Successfully found the block at -15,190,-16.'
sleep .8
snap primed
send 'tp QuartzCircuit -16.5 190 -18.5 24 34'
sleep 1.5
snap released
send 'testforblock -18 190 -16 minecraft:stone_pressure_plate 0'
for _ in {1..100}; do
    if [[ $(grep -Fc 'Successfully found the block at -18,190,-16.' "$out/server.log") == 2 ]]; then break; fi
    sleep .1
done
[[ $(grep -Fc 'Successfully found the block at -18,190,-16.' "$out/server.log") == 2 ]]
python3 - "$out" <<'PY_IMAGE'
from pathlib import Path
from PIL import Image
import sys
def red(name):
    frame=Image.open(Path(sys.argv[1])/(name+'.png')).convert('RGB')
    w,h=frame.size
    return sum(r>105 and g<r*.48 and b<r*.48 for r,g,b in frame.crop((w//2-180,h//2-140,w//2+180,h//2+180)).getdata())
a,b,c=map(red,('idle','powered','released'))
assert b>max(a,c)+20,(a,b,c)
print('Wire pixels (idle, powered, released):',a,b,c)
PY_IMAGE
