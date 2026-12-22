#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25631 xvfb-run -a bash tests/snowball-ui.sh build opengl OUT
# QUARTZ_TEST_PORT=25667 xvfb-run -a bash tests/snowball-ui.sh build opengl OUT egg
# QUARTZ_TEST_PORT=25669 xvfb-run -a bash tests/snowball-ui.sh build opengl OUT bottle
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25631}
item=${4:-snowball}
case "$item" in
    snowball) projectile=Snowball; flights=snowballs; expected_hp=17; stack_id=345; server_item=$item ;;
    egg) projectile=ThrownEgg; flights=eggs; expected_hp=20; stack_id=351; server_item=$item ;;
    bottle) projectile=ThrownExpBottle; flights=experienceBottles; expected_hp=20; stack_id=352; server_item=experience_bottle ;;
    *) exit 2 ;;
esac
[[ $port != 25565 ]]
work=$(mktemp -d)
mkdir -p "$out"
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
export QUARTZ_PROFILE_NAME=QuartzSnowTest QUARTZ_PROFILE_ID=00000000000000000000000000000035
save="$XDG_DATA_HOME/Quartz/Game/saves/Snowball/world.json"
mkdir -p "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")" "$work/server"
cat >"$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONFIG'
[General]
language=en_US
guiScale=2
distance=3
bobbing=false
particles=0
CONFIG
python3 - "$save" "$stack_id" "$item" <<'PY'
import json,sys
item=int(sys.argv[2])
edits=[[x,y,54,3] for x in range(44,54) for y in range(4,11)]
w=dict(format=1,name='Snowball',seed='91',generator='flat',mode=0,
       doMobSpawning=False,dayTime=6000,doDaylightCycle=False,
       position=[48.5,4,48.5],spawn=[48.5,4,48.5],yaw=0,pitch=55 if sys.argv[3]=='bottle' else 0,
       inventory=[[item,3,0]]+[[0,0,0]]*35,edits=edits)
with open(sys.argv[1],'w') as f: json.dump(w,f)
PY
"$build/quartz" "--$backend" >"$out/game.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
open_world() {
    local seen
    seen=$(grep -c 'Graphics backend:' "$out/game.log" || true)
    click 427 235
    xdotool key Return
    for _ in {1..90}; do
        if [[ $(grep -c 'Graphics backend:' "$out/game.log" || true) -gt $seen ]]; then
            sleep .35
            import -window "$win" "$out/$1.png"
            return
        fi
        kill -0 "$pid"
        sleep .15
    done
    echo "No rendered frame for $1" >&2
    return 1
}
save_exit() { click 427 297; cp "$save" "$out/$1.json"; }
open_world local-before
xdotool click --repeat 3 --delay 210 3
sleep .7
xdotool key Escape
sleep .35
save_exit local-survival
if [[ $item == bottle ]]; then
    open_world local-xp-reopened
    sleep 5
    import -window "$win" "$out/local-xp-collected.png"
    xdotool key Escape
    sleep .35
    save_exit local-xp-collected
    python3 - "$out" <<'PY'
from pathlib import Path
import json,sys
out=Path(sys.argv[1])
a,b=(json.loads((out/('local-'+n+'.json')).read_text()) for n in ('survival','xp-collected'))
points=a['experience']['total']+sum(row[-1] for row in a['experienceOrbs'])
assert not a['experienceBottles'] and 9<=points<=33,a
assert b['experience']['total']==points and not b['experienceOrbs'],(points,b['experience'],b['experienceOrbs'])
print(f'Singleplayer: three broken bottles spawned {points} XP; all were picked up after reopening.')
PY
fi
python3 - "$save" "$flights" "$stack_id" <<'PY'
import json,sys
p=sys.argv[1]
with open(p) as f: w=json.load(f)
assert w['inventory'][0][:2]==[0,0],w['inventory'][0]
assert not w[sys.argv[2]],w[sys.argv[2]]
item=int(sys.argv[3])
w.update(mode=1,pitch=-55,inventory=[[item,2,0]]+[[0,0,0]]*35)
with open(p,'w') as f: json.dump(w,f)
PY
open_world local-creative
xdotool click 3 key Escape
sleep .4
save_exit local-flight
open_world local-reopened
xdotool key Escape
sleep .35
save_exit local-resumed
python3 - "$out" "$flights" "$stack_id" <<'PY'
import json,sys
from pathlib import Path
out=Path(sys.argv[1])
a,b=(json.loads((out/f'local-{s}.json').read_text()) for s in ('flight','resumed'))
item=int(sys.argv[3])
assert a['inventory'][0][:2]==b['inventory'][0][:2]==[item,2],(a['inventory'][0],b['inventory'][0])
s,t=a[sys.argv[2]],b[sys.argv[2]]
assert len(s)==len(t)==1 and t[0]['pos'][1]>s[0]['pos'][1],(s,t)
print('Singleplayer: survival consumed three throws; creative retained its stack; saved flight resumed after reopening.')
PY
if [[ $item == egg ]]; then
    python3 - "$save" <<'PY'
import json,sys
from pathlib import Path
p=Path(sys.argv[1]); w=json.loads(p.read_text())
# The original wz oracle yields four chicks when Random starts in this state.
egg=dict(pos=[49.5,5.7,48.5],vel=[0,.11,.6],yaw=0,random=25214048673)
adult=[93,46.5,4,51.5,0,"770",0,0,0,0,0,4,0,{"growingAge":0,"eggLayTime":1}]
w.update(mode=0,yaw=0,pitch=8,inventory=[[0,0,0]]*36,
         eggs=[egg],drops=[],animals=dict(entities=[adult]),position=[48.5,4,48.5])
p.write_text(json.dumps(w))
PY
    open_world local-hatched
    sleep .75
    import -window "$win" "$out/local-chicks.png"
    xdotool key Escape
    sleep .35
    save_exit local-chicks
    open_world local-chicks-reopened
    xdotool key Escape
    sleep .35
    save_exit local-chicks-reopened
    python3 - "$out" <<'PY'
import json,sys
from pathlib import Path
p=Path(sys.argv[1])
a,b=(json.loads((p/(name+'.json')).read_text()) for name in ('local-chicks','local-chicks-reopened'))
def birds(state):
    return {m[5]:m[13] for m in state['animals']['entities'] if m[0]==93}
assert not a['eggs'] and not b['eggs'],(a['eggs'],b['eggs'])
x,y=birds(a),birds(b)
assert x.keys()==y.keys() and len(x)==5 and x['770']['growingAge']==0,x
assert all(-24000<=x[id]['growingAge']<y[id]['growingAge']<=-23900
           for id in x if id!='770'),(x,y)
assert 5900<=x['770']['eggLayTime']<=11999,x
assert any(drop[0][:2]==[351,1] for drop in a['drops']),a['drops']
print('Singleplayer: exactly four chicks with natural spawning off, an adult laid an egg, and reloading preserved the chicks.')
PY
fi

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
expect "$out/server.log" 'Done ('
command_server 'gamerule doMobSpawning false'
command_server 'gamerule doMobLoot false'
command_server 'gamerule doDaylightCycle false'
command_server 'time set 6000'
click 427 282
click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"
xdotool key Return
expect "$out/server.log" 'QuartzSnowTest joined the game'
expect "$out/game.log" 'Java 1.8.9 ready:'
command_server 'tp QuartzSnowTest 0.5 8 0.5 0 0'
sleep 1.1
command_server 'fill -5 189 -3 5 189 12 minecraft:stone'
command_server 'fill -5 190 8 5 196 8 minecraft:stone'
expect "$out/server.log" '176 blocks filled'
expect "$out/server.log" '77 blocks filled'
pitch=0
if [[ $item == bottle ]]; then pitch=12; fi
command_server "tp QuartzSnowTest 0.5 190 0.5 0 $pitch"
command_server "replaceitem entity QuartzSnowTest slot.hotbar.0 minecraft:$server_item 2 0"
command_server 'summon Blaze 0.5 190 4.5 {NoAI:1b,CustomName:"SnowTarget"}'
sleep 1.2
xdotool key 1 click 3
sleep .65
if [[ $item == bottle ]]; then
    # Sample before querying the mob NBT. The orbs fan out from the
    # impact, so use a volume around the target that stops short of the wall.
    command_server 'testfor @e[type=XPOrb,x=-3,y=189,z=2,dx=6,dy=6,dz=3,c=1]'
    expect "$out/server.log" 'Found Experience Orb'
fi
command_server "testfor @e[name=SnowTarget,c=1] {HealF:$expected_hp.0f}"
expect "$out/server.log" 'Found SnowTarget'
if [[ $item == egg ]]; then
    command_server 'entitydata @e[name=SnowTarget,c=1] {CustomNameVisible:1b}'
    expect "$out/server.log" 'Entity data updated to:'
    grep -E 'Entity data updated to:.*HurtByTimestamp:[1-9][0-9]*' "$out/server.log"
fi
if [[ $item == bottle ]]; then
    at=$(wc -c < "$out/server.log")
    command_server 'testfor @e[name=SnowTarget,c=1] {HurtByTimestamp:0}'
    expect "$out/server.log" 'Found SnowTarget' "$at"
    command_server 'tp QuartzSnowTest 0.5 190 3.6 0 0'
    sleep 1.2
fi
at=$(wc -c < "$out/server.log")
command_server "testfor QuartzSnowTest {Inventory:[{Slot:0b,id:\"minecraft:$server_item\",Count:1b}]}"
expect "$out/server.log" 'Found QuartzSnowTest' "$at"
command_server 'kill @e[name=SnowTarget]'
command_server "tp QuartzSnowTest 0.5 190 4.5 0 $pitch"
sleep .8
xdotool click 3
sleep .55
at=$(wc -c < "$out/server.log")
command_server 'testfor QuartzSnowTest {Inventory:[]}'
expect "$out/server.log" 'Found QuartzSnowTest' "$at"
if [[ $item == bottle ]]; then
    command_server 'tp QuartzSnowTest 0.5 190 7.3 180 0'
    sleep 3
    at=$(wc -c < "$out/server.log")
    for points in {6..22}; do command_server "testfor QuartzSnowTest {XpTotal:$points}"; done
    expect "$out/server.log" 'Found QuartzSnowTest' "$at"
    import -window "$win" "$out/network-xp.png"
fi
command_server 'tp QuartzSnowTest 0.5 190 0.5 0 0'
sleep 1.1
import -window "$win" "$out/network-before.png"

# A slow throw from a command provides time to capture the replicated item
# before contact. The tracked pixels must appear within the world, away from
# the crosshair, held item, HUD and command output.
for _ in {1..12}; do
    command_server "summon $projectile 0.92 191.67 4.5 {Motion:[0.0d,0.065d,0.39d]}"
    sleep .16
done &
summons=$!
for index in {00..14}; do
    import -window "$win" "$out/network-flight-$index.png"
    sleep .08
done
wait "$summons"
sleep 1.5
import -window "$win" "$out/network-after.png"
python3 - "$out" "$item" <<'PY'
from PIL import Image
from pathlib import Path
import sys
p=Path(sys.argv[1]); before=Image.open(p/'network-before.png').convert('RGB'); w,h=before.size
region=(w//2-64,h//2-54,w//2-7,h//2+45)
def bright(im):
    crop=im.convert('RGB').crop(region)
    pixels=crop.get_flattened_data() if hasattr(crop,'get_flattened_data') else crop.getdata()
    if sys.argv[2]=='egg':
        return sum(r>140 and r>g+10 and g>b+25 for r,g,b in pixels)
    if sys.argv[2]=='bottle':
        return sum(g>175 and r>145 and g>b+45 for r,g,b in pixels)
    return sum(min(rgb)>185 for rgb in pixels)
a=bright(before); b=max(bright(Image.open(f)) for f in p.glob('network-flight-*.png')); c=bright(Image.open(p/'network-after.png'))
assert b>max(a,c)+16,(a,b,c)
print('Java 1.8.9: throws at a Blaze and an aimed wall each consumed one; replicated projectile appeared and disappeared', (a,b,c))
if sys.argv[2]=='bottle':
    def cloud(im):
        crop=im.convert('RGB').crop((w//2-70,h//2-65,w//2+70,h//2+65))
        pixels=crop.get_flattened_data() if hasattr(crop,'get_flattened_data') else crop.getdata()
        return sum(45<g<138 and 118<b<223 and b>g+42 and b>r+67 for r,g,b in pixels)
    frames=list(p.glob('network-flight-*.png'))
    peak=max(frames,key=lambda f:cloud(Image.open(f)))
    a=cloud(before); b=cloud(Image.open(peak)); c=cloud(Image.open(p/'network-after.png'))
    assert b>max(a,c)+20,(a,b,c)
    (p/'network-smash.png').write_bytes(peak.read_bytes())
    xp=Image.open(p/'network-xp.png').convert('RGB').crop((w//2-184,h-75,w//2+184,h-47))
    pixels=xp.get_flattened_data() if hasattr(xp,'get_flattened_data') else xp.getdata()
    assert sum(g>145 and g>r+24 and g>b+34 for r,g,b in pixels)>20,"XP bar did not update"
    print('Java 1.8.9: blue world-event cloud appeared and expired', (a,b,c))
PY
if [[ $item == egg ]]; then
    for _ in {1..100}; do
        command_server 'summon ThrownEgg -1.5 190.2 6.5 {Motion:[0.0d,-0.6d,0.0d]}'
    done
    sleep 1.7
    command_server 'entitydata @e[type=Chicken,c=1] {CustomName:"Hatched"}'
    expect "$out/server.log" 'CustomName:"Hatched"'
    grep -E 'Entity data updated to:.*Age:-[1-9][0-9]*' "$out/server.log"
    command_server 'tp QuartzSnowTest 0.5 190 1.5 0 18'
    sleep .65
    import -window "$win" "$out/network-chicks.png"
fi
grep -iF "Graphics backend: $backend" "$out/game.log" | head -1
