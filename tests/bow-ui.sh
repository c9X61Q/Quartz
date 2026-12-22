#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25663 xvfb-run -a bash tests/bow-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25663}
[[ $port != 25565 ]]
work=$(mktemp -d)
mkdir -p "$out" "$work/server"
pid= server=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    if [[ $server ]] && kill -0 "$server" 2>/dev/null; then
        printf '%s\n' stop >&9
        for _ in {1..40}; do kill -0 "$server" 2>/dev/null || break; sleep .1; done
        kill "$server" 2>/dev/null || true
        wait "$server" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
export QUARTZ_PROFILE_NAME=QuartzBowTest QUARTZ_PROFILE_ID=00000000000000000000000000000046
save="$XDG_DATA_HOME/Quartz/Game/saves/Bow/world.json"
mkdir -p "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
cat >"$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONFIG'
[General]
language=en_US
guiScale=2
distance=3
bobbing=false
particles=0
CONFIG
python3 - "$save" <<'PY'
import json,sys
edits=[[x,y,54,3] for x in range(43,54) for y in range(4,10)]
w=dict(format=1,name='Bow',seed='91',generator='flat',mode=0,doMobSpawning=False,
       dayTime=6000,doDaylightCycle=False,position=[48.5,4,48.5],spawn=[48.5,4,48.5],yaw=0,pitch=0,
       inventory=[[350,1,0],[343,3,0]]+[[0,0,0]]*34,edits=edits)
with open(sys.argv[1],'w') as f: json.dump(w,f)
PY
"$build/quartz" "--$backend" >"$out/game.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
shot() { xdotool mousedown 3; sleep 1.22; xdotool mouseup 3; }
open_world() {
    local seen
    seen=$(grep -c 'Graphics backend:' "$out/game.log" || true)
    click 427 235
    xdotool key Return
    for _ in {1..100}; do
        if [[ $(grep -c 'Graphics backend:' "$out/game.log" || true) -gt $seen ]]; then
            sleep .7
            return
        fi
        kill -0 "$pid"
        sleep .14
    done
    echo "No rendered game frame" >&2
    return 1
}
save_exit() {
    xdotool key Escape
    sleep .4
    click 427 297
    cp "$save" "$out/$1.json"
}
open_world
import -window "$win" "$out/idle.png"
xdotool click 3                      # Too short to shoot.
xdotool mousedown 3
sleep .37
import -window "$win" "$out/draw-early.png"
sleep .9
import -window "$win" "$out/draw-full.png"
xdotool key 9 mouseup 3 key 1        # Switch while drawing; never shoot.
sleep .7
xdotool key F5 F5
xdotool mousedown 3
sleep .5
import -window "$win" "$out/draw-third-front.png"
xdotool key 9 mouseup 3 key 1 F5
sleep .55
shot
sleep .8
import -window "$win" "$out/embedded.png"
save_exit embedded
open_world
xdotool keydown w
sleep 1.8
xdotool keyup w
sleep .4
save_exit picked-up
python3 - "$out" <<'PY'
import json,sys
from pathlib import Path
from PIL import Image,ImageChops
p=Path(sys.argv[1])
a,b=(json.loads((p/f'{s}.json').read_text()) for s in ('embedded','picked-up'))
assert a['inventory'][0][:3]==[350,1,1] and a['inventory'][1][:2]==[343,2],a['inventory'][:2]
assert len(a['arrows'])==1 and a['arrows'][0]['ground'] and a['arrows'][0]['pickup']==1,a['arrows']
assert b['inventory'][0][:3]==[350,1,1] and b['inventory'][1][:2]==[343,3],b['inventory'][:2]
assert not b['arrows'],b['arrows']
def hand(name):
    im=Image.open(p/f'{name}.png').convert('RGB')
    return im.crop((460,230,838,428))
for names in [('idle','draw-early'),('draw-early','draw-full')]:
    pixels=sum(max(rgb)>30 for rgb in ImageChops.difference(*(hand(n) for n in names)).getdata())
    assert pixels>120,names
print('Local bow: short draw and slot switches canceled, render poses changed, one arrow paid durability/ammo, embed survived save and reload, arrow picked up.')
PY
python3 - "$save" <<'PY'
import json,sys
p=sys.argv[1]
w=json.load(open(p))
w['position']=[48.5,4,48.5]
w['inventory'][0]=[350,1,0,[[50,1],[51,1]]]
w['edits']=[e for e in w['edits'] if e[:3]!=[48,5,54]]+[[48,5,54,313]]
json.dump(w,open(p,'w'))
PY
open_world
shot
sleep .55
save_exit flame-tnt
python3 - "$out/flame-tnt.json" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
assert w['inventory'][0][:3]==[350,1,1] and w['inventory'][1][:2]==[343,3],w['inventory'][:2]
assert len(w['primedTnt'])==1 and 0<w['primedTnt'][0][6]<80 and w['primedTnt'][0][7],w['primedTnt']
assert not any(e==[48,5,54,313] for e in w['edits'])
print('Local Flame and Infinity: arrow lit TNT, the live fuse was saved, and the ammo stack was preserved.')
PY

server_jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
cat >"$work/server/server.properties" <<CONFIG
server-ip=127.0.0.1
server-port=$port
online-mode=false
level-type=FLAT
generate-structures=false
gamemode=0
spawn-protection=0
view-distance=4
difficulty=2
CONFIG
printf '%s\n' 'eula=true' >"$work/server/eula.txt"
mkfifo "$work/server/console"
exec 9<> "$work/server/console"
(cd "$work/server" && exec "$java" -Xms192M -Xmx384M -jar "$server_jar" nogui <&9) >"$out/server.log" 2>&1 &
server=$!
command_server() { printf '%s\n' "$*" >&9; }
expect() {
    local file=$1 needle=$2 offset=${3:-0}
    for _ in {1..150}; do
        if tail -c "+$((offset+1))" "$file" | grep -F -- "$needle" >/dev/null; then return; fi
        kill -0 "$server" "$pid"
        sleep .16
    done
    tail -28 "$file" >&2
    echo "Missing: $needle" >&2
    return 1
}
server_test() {
    local result=$1 command=$2 at
    at=$(wc -c < "$out/server.log")
    command_server "$command"
    expect "$out/server.log" "$result" "$at"
}
expect "$out/server.log" 'Done ('
command_server 'gamerule doMobSpawning false'
command_server 'gamerule doDaylightCycle false'
command_server 'time set 6000'
click 427 282
click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"
xdotool key Return
expect "$out/server.log" 'QuartzBowTest joined the game'
expect "$out/game.log" 'Java 1.8.9 ready:'
command_server 'tp QuartzBowTest 0.5 8 0.5 0 0'
sleep 1.15
command_server 'fill -5 189 -3 5 189 12 minecraft:stone'
command_server 'fill -5 190 8 5 197 8 minecraft:stone'
expect "$out/server.log" '176 blocks filled'
expect "$out/server.log" '88 blocks filled'
command_server 'tp QuartzBowTest 0.5 190 0.5 0 0'
command_server 'replaceitem entity QuartzBowTest slot.hotbar.0 minecraft:bow 1 7 {ench:[{id:48s,lvl:3s},{id:50s,lvl:1s},{id:51s,lvl:1s}],display:{Name:"Named Bow Fixture"}}'
command_server 'replaceitem entity QuartzBowTest slot.hotbar.1 minecraft:arrow 1'
sleep 1.25
xdotool mousedown 3
sleep 1.22
import -window "$win" "$out/network-draw.png"
xdotool mouseup 3
sleep .7
import -window "$win" "$out/network-arrow.png"
server_test 'Found Arrow' 'testfor @e[type=Arrow,c=1] {inGround:1b,pickup:2b,damage:4.0d}'
server_test 'Found QuartzBowTest' 'testfor QuartzBowTest {Inventory:[{Slot:0b,id:"minecraft:bow",Damage:8s,tag:{display:{Name:"Named Bow Fixture"}}},{Slot:1b,id:"minecraft:arrow",Count:1b}]}'
command_server 'kill @e[type=Arrow]'
command_server 'tp QuartzBowTest 0.5 190 0.5 0 14'
command_server 'summon Pig 0.5 190 4.5 {NoAI:1b,CustomName:"BowTarget"}'
sleep .8
shot
sleep 1.45
server_test 'Found item.item.porkchopCooked' 'testfor @e[type=Item] {Item:{id:"minecraft:cooked_porkchop"}}'
server_test 'Found QuartzBowTest' 'testfor QuartzBowTest {Inventory:[{Slot:0b,id:"minecraft:bow",Damage:9s},{Slot:1b,id:"minecraft:arrow",Count:1b}]}'
echo 'Java 1.8.9: tagged bow retained its name; Power and Infinity applied, durability advanced twice, and the pig died.'
grep -im1 -F "Graphics backend: $backend" "$out/game.log"
