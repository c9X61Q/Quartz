#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25583 xvfb-run -a bash tests/particles-multiplayer-ui.sh build opengl OUT [Mellow-v3.5.1.zip]
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/particles-ui/$backend}")
jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
port=${QUARTZ_TEST_PORT:-25583}
[[ $port != 25565 ]]
args=(--"$backend")
if [[ ${4:-} ]]; then args+=(--shader-pack "$(realpath "$4")"); fi
mkdir -p "$out"
work=$(mktemp -d)
pid= server=
command_server() { printf '%s\n' "$*" >&9; }
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    if [[ $server ]] && kill -0 "$server" 2>/dev/null; then
        command_server stop || true
        for _ in {1..35}; do
            if ! kill -0 "$server" 2>/dev/null; then break; fi
            sleep .1
        done
        kill "$server" 2>/dev/null || true
        wait "$server" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" QUARTZ_PROFILE_NAME=QuartzFxTest
export QUARTZ_QSB="${QUARTZ_QSB:-$root/.local/tools/qsb}"
export QUARTZ_PROFILE_ID=00000000000000000000000000000001
mkdir -p "$XDG_CONFIG_HOME/Quartz"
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
printf '%s\n' 'eula=true' >"$work/eula.txt"
mkfifo "$work/console"
exec 9<> "$work/console"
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
expect "$out/server.log" 'Starting minecraft server version 1.8.9'
expect "$out/server.log" 'Done ('
command_server 'gamerule doMobSpawning false'
command_server 'gamerule doDaylightCycle false'
command_server 'gamerule doTileDrops false'
command_server 'time set 6000'
"$build/quartz" "${args[@]}" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
if [[ ${4:-} ]]; then expect "$out/client.log" 'OptiFine shader pack loaded:'; fi
sleep .65
click 427 282
click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"
xdotool key Return
expect "$out/server.log" 'QuartzFxTest joined the game'
expect "$out/client.log" 'Java 1.8.9 ready:'
grep -iF "Graphics backend: $backend" "$out/client.log"
if [[ ${4:-} ]]; then expect "$out/client.log" 'Mellow Overworld scene and post passes submitted:'; fi

command_server 'tp QuartzFxTest 0.5 8 0.5 0 0'
sleep 1.25
command_server 'fill -5 189 -3 5 189 12 minecraft:stone'
command_server 'fill -5 190 8 5 196 8 minecraft:stone'
expect "$out/server.log" '176 blocks filled'
expect "$out/server.log" '77 blocks filled'
command_server 'tp QuartzFxTest 0.5 190 0.5 0 0'
sleep 2
snap baseline
# Count 0: RGB is (offset * speed). Spray single red ambient spells at an
# exact location across successive server ticks so a screenshot can catch them.
spray() { for _ in {1..12}; do command_server "$@"; sleep .13; done; }
sample() {
    local shot=$1;shift
    spray "$@" &
    local sprays=$!
    sleep .9
    snap "$shot"
    wait "$sprays"
    sleep 2.5
}
if [[ ${QUARTZ_FIREWORK_PARTICLES:-0} == 1 ]]; then
    command_server 'tp QuartzFxTest 0.5 190 0.5 0 -26'
    sleep 1
    snap rocket-baseline
    # This goes through the FireworksItem watcher, the vanilla rocket entity
    # tick and its status 17; no /particle commands emulate the explosion.
    command_server 'summon FireworksRocketEntity 0.5 191.75 5.4 {Life:0,LifeTime:12,Motion:[0.0d,0.03d,0.0d],FireworksItem:{id:"minecraft:fireworks",Count:1b,tag:{Fireworks:{Flight:1b,Explosions:[{Type:1b,Trail:1b,Flicker:1b,Colors:[16711680],FadeColors:[65280]},{Type:2b,Colors:[16711935]}]}}}}'
    sleep .4
    snap rocket-flight
    sleep .58
    snap rocket-burst
    sleep .4
    snap rocket-fade
    sleep 3.8
    snap rocket-settled
    expect "$out/server.log" 'Object successfully summoned'

    # Only survival/adventure players naturally receive the elder curse.
    # Seal the elder out of view and wait for its staggered 1200-tick check.
    command_server 'gamemode survival QuartzFxTest'
    command_server 'tp QuartzFxTest 0.5 190 0.5 0 0'
    command_server 'difficulty normal'
    command_server 'fill -6 183 -6 -2 188 -2 minecraft:stone'
    command_server 'fill -5 184 -5 -3 187 -3 minecraft:water'
    sleep .6
    snap curse-baseline
    command_server 'summon Guardian -4 184 -4 {Elder:1b,PersistenceRequired:1b,Silent:1b}'
    # testfor only announces the matches; use the server's potion state as
    # the recording trigger. A particle command would miss the game-state path.
    for _ in {1..350}; do
        command_server 'testfor QuartzFxTest {ActiveEffects:[{Id:4b,Amplifier:2b}]}'
        if grep -Fq 'Found QuartzFxTest' "$out/server.log"; then break; fi
        sleep .2
    done
    expect "$out/server.log" 'Found QuartzFxTest'
    snap curse-start
    sleep .44
    snap curse-half
    sleep .45
    snap curse-end
    sleep 1.1
    snap curse-settled
    command_server 'setblock 0 191 3 minecraft:dirt'
    sleep .3
    xdotool mousemove --window "$win" 427 240 mousedown 1
    sleep 1.35
    xdotool mouseup 1
    command_server 'testforblock 0 191 3 minecraft:dirt'
    expect "$out/server.log" 'Successfully found the block at 0,191,3'
    command_server 'effect QuartzFxTest 4 0'
    sleep .3
    xdotool mousedown 1
    sleep 1.35
    xdotool mouseup 1
    # The same cell must now be air: the player can break dirt once the
    # removal packet has cleared the slowdown.
    command_server 'testforblock 0 191 3 minecraft:air'
    for _ in {1..35}; do
        if [[ $(grep -Fc 'Successfully found the block at 0,191,3' "$out/server.log") == 2 ]]; then break; fi
        sleep .1
    done
    [[ $(grep -Fc 'Successfully found the block at 0,191,3' "$out/server.log") == 2 ]]

    python3 - "$out" <<'PY'
from PIL import Image
from pathlib import Path
import sys
p=Path(sys.argv[1])
def rgb(name,rect):
    img=Image.open(p/(name+".png")).convert("RGB")
    region=img.crop(tuple(int(k*n) for k,n in zip(rect,img.size*2)))
    return list(region.get_flattened_data() if hasattr(region,"get_flattened_data") else region.getdata())
def count(shot,base,rect,test):
    return sum(test(a,b) for a,b in zip(rgb(shot,rect),rgb(base,rect)))
def bright_red(a,b):
    return a[0]>120 and a[0]-a[1]>65 and a[0]-a[2]>65 and a[0]-max(a[1:])>b[0]-max(b[1:])+50
def changed(a,b):
    return max(abs(i-j) for i,j in zip(a,b))>25
sky=(.21,.04,.79,.9)
center=(.2,.12,.8,.79)
stats={
    "burst":count("rocket-burst","rocket-baseline",sky,bright_red),
    "fade":count("rocket-fade","rocket-baseline",sky,bright_red),
    "rocket-settled":count("rocket-settled","rocket-baseline",sky,bright_red),
    "curse-start":count("curse-start","curse-baseline",center,changed),
    "curse-half":count("curse-half","curse-baseline",center,changed),
    "curse-end":count("curse-end","curse-baseline",center,changed),
    "curse-settled":count("curse-settled","curse-baseline",center,changed),
}
print(stats)
assert max(stats["burst"],stats["fade"])>150 and stats["rocket-settled"]<60,stats
assert max(stats["curse-start"],stats["curse-half"],stats["curse-end"])>1000,stats
assert stats["curse-settled"]<max(stats["curse-start"],stats["curse-half"],stats["curse-end"])*.25,stats
PY
    exit
fi
if [[ ${QUARTZ_AMBIENT_PARTICLES:-0} == 1 ]]; then
    # Test overlap with geometry and actual block/entity events, not just
    # success responses to /particle.
    sample portal particle portal 0.80 191.38 4.2 0.42 0.15 0.20 0.42 34 force
    sample glyphs particle enchantmenttable 0.94 192.13 4.2 0.25 0.11 0.14 0.36 34 force
    sample snow particle snowshovel 0.55 191.82 4.2 0.56 0.27 0.23 0.06 30 force
    command_server 'particle footstep 1.4 190.01 3.4 0 0 0 0 1 force'
    sleep .4
    snap footprint
    command_server 'particle barrier 0.9 191.64 4.1 0 0 0 0 1 force'
    sleep .4
    snap barrier
    sleep 10 # The footprint lasts 200 ticks, longer than the barrier icon.
    snap expired

    command_server 'setblock 0 190 3 minecraft:noteblock 0 replace {note:12b}'
    sleep .65
    snap before-note
    # A powered note block sends the block-action packet (0x24).
    pulse_note() {
        for _ in {1..8}; do
            command_server 'setblock -1 190 3 minecraft:redstone_block'
            sleep .22
            command_server 'setblock -1 190 3 minecraft:air'
            sleep .19
        done
    }
    pulse_note &
    pulsing=$!
    sleep 1.36
    snap note-block
    wait "$pulsing"
    command_server 'setblock 0 190 3 minecraft:air'

    # Feeding an adult sheep produces status 18 via tm, not a particle packet.
    command_server 'summon Sheep 0.5 190 2.8 {NoAI:1b,CustomName:"ParticleSheep"}'
    command_server 'replaceitem entity QuartzFxTest slot.hotbar.0 minecraft:wheat 10'
    command_server 'tp QuartzFxTest 0.5 190 0.5 0 12'
    sleep .85
    snap before-feed
    xdotool key 1
    xdotool click 3
    sleep .22
    snap sheep-hearts
    expect "$out/server.log" 'Object successfully summoned'

    python3 - "$out" <<'PY'
from PIL import Image
from pathlib import Path
import sys
p=Path(sys.argv[1])
def delta(name,baseline="baseline",region=(.26,.14,.74,.93),threshold=15,tint=None):
    a,b=(Image.open(p/(s+".png")).convert("RGB") for s in (name,baseline))
    rect=tuple(int(k*n) for k,n in zip(region,(a.width,a.height)*2))
    count=0
    def pixels(image):
        return image.get_flattened_data() if hasattr(image,"get_flattened_data") else image.getdata()
    for u,v in zip(pixels(a.crop(rect)),pixels(b.crop(rect))):
        if tint=="red":
            count+=(u[0]-max(u[1:]))-(v[0]-max(v[1:]))>threshold
        elif tint=="violet":
            count+=(u[2]-u[1])-(v[2]-v[1])>threshold
        else:
            count+=max(abs(x-y) for x,y in zip(u,v))>threshold
    return count
stats={s:delta(s) for s in ("portal","glyphs","snow","barrier","expired")}
stats["footprint"]=delta("footprint",region=(.25,.69,.70,.94),threshold=4)
stats["note-block"]=delta("note-block","before-note",region=(.42,.44,.58,.66),threshold=25,tint="violet")
stats["sheep-hearts"]=delta("sheep-hearts","before-feed",region=(.21,.08,.78,.51),tint="red",threshold=37)
print(stats)
assert min(stats[s] for s in ("portal","glyphs","snow"))>38,stats
assert stats["footprint"]>12 and stats["barrier"]>400,stats
assert stats["expired"]<10,stats
assert stats["note-block"]>18 and stats["sheep-hearts"]>24,stats
PY
    exit
fi
sample ambient particle mobSpellAmbient 0.62 191.65 4.2 1 0 0 1 0 force
sample covered particle mobSpellAmbient 0.62 191.65 9.2 1 0 0 1 0 force
# Larger count, encoded block-state argument and nonzero position/velocity spread.
sample dust particle blockdust_12 1.15 191.7 4.2 0.38 0.25 0.23 0.035 70 force
sample flame particle flame 0.77 191.62 4.2 0.22 0.16 0.17 0.01 22 force
command_server 'setblock 0 191 3 minecraft:gold_block'
sleep .55
command_server 'setblock 0 191 3 minecraft:air 0 destroy'
sleep .27
snap broken
sleep 2
snap settled
# Throw vanilla instant-healing potions directly against a wall. This
# exercises the world-effect packet instead of the /particle packet.
sample splash 'summon ThrownPotion 0.7 191.8 7.8 {Potion:{id:"minecraft:potion",Count:1b,Damage:16421s},Motion:[0.0d,0.0d,0.45d]}'
# Check the tinted hanging drip and the emissive lava pop. Run them last
# so longer-lived drips and their landing splashes cannot affect old captures.
sample water-drip particle dripWater 0.77 191.62 4.2 0.16 0.12 0.12 0 24 force
sleep 2
sample lava-pop particle lava 0.77 191.52 4.2 0.2 0.08 0.12 0 12 force
expect "$out/server.log" 'mobSpellAmbient'
expect "$out/server.log" 'blockdust_12'
expect "$out/server.log" 'dripWater'
expect "$out/server.log" 'lava'
expect "$out/server.log" 'Object successfully summoned'
python3 - "$out" "${4:-}" <<'PY'
from PIL import Image
from pathlib import Path
from sys import argv
path=Path(argv[1]); pack=bool(argv[2])
def region(name):
    image=Image.open(path/(name+".png")).convert("RGB")
    w,h=image.size
    crop=image.crop((int(w*.43),int(h*.34),int(w*.73),int(h*.70)))
    return list(crop.get_flattened_data() if hasattr(crop,"get_flattened_data") else crop.getdata())
base=region("baseline")
def changed(name,threshold=20):
    return sum(max(abs(x-y) for x,y in zip(a,b))>threshold for a,b in zip(region(name),base))
def reds(name):
    return sum((a[0]-a[1])-(b[0]-b[1])>12 for a,b in zip(region(name),base))
def blues(name):
    return sum((a[2]-a[0])-(b[2]-b[0])>18 for a,b in zip(region(name),base))
covered=reds("covered")
assert reds("ambient")>covered+20,(reds("ambient"),covered)
assert changed("dust")>changed("covered")+70,(changed("dust"),changed("covered"))
assert changed("covered")<12,changed("covered")
assert changed("flame")>100,changed("flame")
assert blues("water-drip")>30,blues("water-drip")
assert changed("lava-pop")>75,changed("lava-pop")
assert changed("broken")>20,changed("broken")
assert changed("settled")<12,changed("settled")
assert changed("splash")>45,changed("splash")
print("Checked ambient-spell wall occlusion, dust, flame, water drips, lava pops and world effects;",
      "Mellow" if pack else "stock renderer",
      {s:changed(s) for s in ("ambient","covered","dust","flame","water-drip","lava-pop","broken","settled","splash")})
PY
