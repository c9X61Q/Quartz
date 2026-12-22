#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25675 xvfb-run -a bash tests/redstone-components-multiplayer-ui.sh build opengl OUTPUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?backend}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25675}
[[ $port != 25565 && -z $(ss -Hltn "sport = :$port") ]]
jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
work=$(mktemp -d)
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
export QUARTZ_PROFILE_ID=00000000000000000000000000000064
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
cat >"$work/server.properties" <<EOF
server-ip=127.0.0.1
server-port=$port
online-mode=false
level-type=FLAT
level-seed=231
generate-structures=false
gamemode=0
spawn-protection=0
view-distance=4
difficulty=0
EOF
printf '%s\n' eula=true >"$work/eula.txt"
mkfifo "$work/console"
exec 9<>"$work/console"
(cd "$work"; exec "$java" -Xms192M -Xmx384M -jar "$jar" nogui <&9) >"$out/server.log" 2>&1 &
server=$!
expect() {
    local log=$1 needle=$2 count=${3:-1}
    for _ in {1..120}; do
        if [[ $(grep -Fc -- "$needle" "$log" || true) -ge $count ]]; then return; fi
        kill -0 "$server"
        if [[ $pid ]]; then kill -0 "$pid"; fi
        sleep .15
    done
    tail -35 "$log" >&2
    echo "Missing: $needle ($count times)" >&2
    return 1
}
check() {
    local needle="Successfully found the block at $1,$2,$3."
    local seen
    seen=$(grep -Fc "$needle" "$out/server.log" || true)
    send "testforblock $*"
    expect "$out/server.log" "$needle" "$((seen+1))"
}
expect "$out/server.log" 'Done ('
send 'gamerule doMobSpawning false'
send 'gamerule doDaylightCycle false'
send 'time set 6000'
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .32; }
sleep .65
click 427 282; click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"; xdotool key Return
expect "$out/server.log" 'QuartzCircuit joined the game'
expect "$out/client.log" 'Java 1.8.9 ready:'
send 'tp QuartzCircuit 48.5 8 47.5'
sleep .8
send 'fill 42 189 44 54 189 54 minecraft:stone'
send 'setblock 47 190 50 minecraft:redstone_wire'
send 'setblock 46 190 50 minecraft:unpowered_repeater 3'
send 'setblock 45 190 50 minecraft:redstone_wire'
send 'setblock 51 190 50 minecraft:redstone_block'
send 'replaceitem entity QuartzCircuit slot.hotbar.0 minecraft:lever 2'
send 'replaceitem entity QuartzCircuit slot.hotbar.1 minecraft:repeater 2'
send 'replaceitem entity QuartzCircuit slot.hotbar.2 minecraft:redstone_torch 2'
send 'tp QuartzCircuit 48.5 190 47.5 0 28.3'
sleep .8
xdotool click 3
check 48 190 50 minecraft:lever 5
xdotool click 3
check 48 190 50 minecraft:lever 13
check 46 190 50 minecraft:powered_repeater 3
import -window "$win" "$out/powered.png"
send 'tp QuartzCircuit 46.5 190 47.5 0 27'
sleep .5
xdotool key 2
for _ in {1..3}; do xdotool click 3; sleep .25; done
check 46 190 50 minecraft:powered_repeater 15
import -window "$win" "$out/four-ticks.png"
send 'tp QuartzCircuit 49.5 190 47.5 0 28.3'
sleep .5
xdotool key 3; xdotool click 3
check 49 190 50 minecraft:redstone_torch 5
import -window "$win" "$out/torch.png"
xdotool click 1
check 49 190 50 minecraft:air
echo 'Local vanilla server confirmed lever placement and switching, repeater state and delay, and torch placement and breaking.'
grep 'Graphics backend:' "$out/client.log"
