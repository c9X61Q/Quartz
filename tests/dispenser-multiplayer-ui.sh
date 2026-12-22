#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25671 xvfb-run -a bash tests/dispenser-multiplayer-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?backend}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25671}
[[ $port != 25565 && -z $(ss -Hltn "sport = :$port") ]]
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
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" QUARTZ_PROFILE_NAME=QuartzDispenser
export QUARTZ_PROFILE_ID=00000000000000000000000000000063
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
    for _ in {1..160}; do
        if [[ $(grep -Fc -- "$needle" "$log" || true) -ge $count ]]; then return; fi
        kill -0 "$server" 2>/dev/null
        if [[ $pid ]]; then kill -0 "$pid" 2>/dev/null; fi
        sleep .15
    done
    tail -40 "$log" >&2
    echo "Missing: $needle ($count times)" >&2
    return 1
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
snap() { import -window "$win" "$out/$1.png"; }
sleep .65
click 427 282
click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"
xdotool key Return
expect "$out/server.log" 'QuartzDispenser joined the game'
expect "$out/client.log" 'Java 1.8.9 ready:'
send 'tp QuartzDispenser -16.5 8 -16.5'
sleep .8
send 'fill -24 189 -24 -10 189 -10 minecraft:bedrock'
send 'fill -23 190 -21 -10 192 -21 minecraft:stone'
send 'setblock -16 190 -16 minecraft:dispenser 2 replace {CustomName:"Arrow rack"}'
send 'replaceitem entity QuartzDispenser slot.hotbar.0 minecraft:arrow 3'
send 'tp QuartzDispenser -15.5 190 -18.5 0 28'
sleep .8
xdotool click 3; sleep .5
snap opened
xdotool keydown Shift_L
click 283 374
xdotool keyup Shift_L
snap inserted
send 'testforblock -16 190 -16 minecraft:dispenser 2 {Items:[{Slot:0b,id:"minecraft:arrow",Count:3b}]}'
found='Successfully found the block at -16,190,-16.'
expect "$out/server.log" "$found"
xdotool key e; sleep .3
send 'tp QuartzDispenser -17.5 190 -18.5 -35 28'
sleep .5
send 'setblock -15 190 -16 minecraft:redstone_block'
sleep .9
snap fired
send 'testforblock -16 190 -16 minecraft:dispenser 10 {Items:[{Slot:0b,id:"minecraft:arrow",Count:2b}]}'
expect "$out/server.log" "$found" 2
send 'testfor @e[type=Arrow] {pickup:1b}'
expect "$out/server.log" 'Found Arrow'
sleep .6
send 'testforblock -16 190 -16 minecraft:dispenser 10 {Items:[{Slot:0b,id:"minecraft:arrow",Count:2b}]}'
expect "$out/server.log" "$found" 3
send 'setblock -15 190 -16 minecraft:air'
send 'kill @e[type=Arrow]'
send 'clear QuartzDispenser minecraft:arrow'
send 'tp QuartzDispenser -15.5 190 -18.5 0 28'
sleep .55
xdotool click 3; sleep .4
snap reopened
xdotool keydown Shift_L
click 391 124
xdotool keyup Shift_L
send 'testfor QuartzDispenser {Inventory:[{Slot:8b,id:"minecraft:arrow",Count:2b}]}'
expect "$out/server.log" 'Found QuartzDispenser'
send 'testforblock -16 190 -16 minecraft:dispenser 2 {Items:[]}'
expect "$out/server.log" "$found" 4
grep -iF "Graphics backend: $backend" "$out/client.log"
printf '%s\n' 'Original server verified the container and Shift order, one redstone discharge, and a recoverable arrow.'
