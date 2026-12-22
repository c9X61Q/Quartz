#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25647 xvfb-run -a -s '-screen 0 1800x600x24' bash tests/experience-multiplayer-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25647}
[[ $port != 25565 ]]
jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
work=$(mktemp -d)
mkdir -p "$out"
server= capture=
pids=()
send() { printf '%s\n' "$*" >&9; }
cleanup() {
    if [[ $capture ]]; then kill "$capture" 2>/dev/null || true; wait "$capture" 2>/dev/null || true; fi
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; done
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
    for _ in {1..160}; do
        if grep -Fq -- "$2" "$1"; then return; fi
        kill -0 "$server" 2>/dev/null
        sleep .15
    done
    tail -35 "$1" >&2
    echo "Missing: $2" >&2
    return 1
}
client() {
    local name=$1 id=$2 left=$3
    mkdir -p "$work/$name/Quartz"
    printf '%s\n' '[General]' language=en_US guiScale=2 distance=2 bobbing=false particles=2 pauseOnBlur=false >"$work/$name/Quartz/Game.conf"
    XDG_CONFIG_HOME="$work/$name" XDG_DATA_HOME="$work/$name/data" QUARTZ_PROFILE_NAME="$name" \
        QUARTZ_PROFILE_ID="$id" "$build/quartz" "--$backend" >"$out/$name.log" 2>&1 &
    local pid=$!
    pids+=("$pid")
    win=$(timeout 20 xdotool search --sync --all --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    # X11 captures screen pixels. Overlapping windows can show the other
    # client's HUD even when import was given the intended window ID.
    xdotool windowmove "$win" "$left" 0
    xdotool windowraise "$win" windowfocus "$win"
    sleep .65
    xdotool mousemove --window "$win" 427 282 click 1
    sleep .4
    xdotool mousemove --window "$win" 427 397 click 1
    sleep .4
    xdotool key ctrl+a
    xdotool type "127.0.0.1:$port"
    xdotool key Return
    sleep .5
    import -window "$win" "$out/$name-connecting.png"
    expect "$out/server.log" "$name joined the game"
    expect "$out/$name.log" 'Java 1.8.9 ready:'
    grep -iF "Graphics backend: $backend" "$out/$name.log"
}
expect "$out/server.log" 'Done ('
send 'gamerule doMobSpawning false'
send 'gamerule doDaylightCycle false'
send 'time set 6000'
client QuartzWatcher 00000000000000000000000000000051 0
watch=$win
xdotool key Escape
sleep .4
client QuartzPicker 00000000000000000000000000000052 900
pick=$win
xdotool key Escape
sleep .4
send 'tp QuartzWatcher -17.5 9 -22.5 0 11'
send 'tp QuartzPicker -17.5 9 -17.5 0 11'
sleep 1.5
send 'fill -25 189 -26 -11 189 -10 minecraft:bedrock'
expect "$out/server.log" 'blocks filled'
send 'tp QuartzWatcher -17.5 190 -22.5 0 11'
send 'tp QuartzPicker -17.5 190 -17.5 0 11'
xdotool windowraise "$watch" windowfocus "$watch"
sleep .25
xdotool mousemove --window "$watch" 427 155 click 1
sleep 1
# Record a server-spawned orb moving to the other player. Keep particle
# quality at Minimal to ensure it doesn't suppress an XP entity or its trail.
ffmpeg -hide_banner -loglevel error -y -threads 1 -f x11grab -framerate 40 -window_id "$watch" \
    -i "$DISPLAY" -t 5 -c:v ffv1 -threads 1 "$out/other-pickup.mkv" >"$out/capture.log" 2>&1 &
capture=$!
sleep .4
send 'summon XPOrb -19.75 190 -17.5 {Value:10s,Motion:[0d,0d,0d]}'
expect "$out/server.log" 'Object successfully summoned'
wait "$capture"
capture=
send 'testfor QuartzPicker {XpTotal:10,XpLevel:1}'
expect "$out/server.log" 'Found QuartzPicker'
send 'testfor QuartzWatcher {XpTotal:0,XpLevel:0}'
expect "$out/server.log" 'Found QuartzWatcher'
import -window "$watch" "$out/watcher-after.png"
xdotool key Escape
sleep .4
xdotool windowraise "$pick" windowfocus "$pick"
sleep .25
xdotool mousemove --window "$pick" 427 155 click 1
sleep .55
import -window "$pick" "$out/picker-after.png"
send 'xp 9 QuartzPicker'
expect "$out/server.log" 'Given 9 experience to QuartzPicker'
sleep .55
import -window "$pick" "$out/picker-level-2.png"
send 'testfor QuartzPicker {XpTotal:19,XpLevel:2}'
# A new data match is required; the earlier XpTotal:10 match does not count.
for _ in {1..80}; do
    [[ $(grep -c 'Found QuartzPicker' "$out/server.log") -ge 2 ]] && break
    sleep .1
done
[[ $(grep -c 'Found QuartzPicker' "$out/server.log") -ge 2 ]]
python3 - "$out" <<'VERIFY'
from pathlib import Path
import statistics,subprocess,sys
from PIL import Image
out=Path(sys.argv[1])
w=Image.open(out/"watcher-after.png").width
h=Image.open(out/"watcher-after.png").height
# Exclude the HUD. No terrain or skin in this fixture has this bright green.
left,top=w//2-45,h//2-55
width,height=245,135
movie=out/"other-pickup.mkv"
frames=subprocess.Popen(["ffmpeg","-v","error","-i",str(movie),"-vf",
    f"crop={width}:{height}:{left}:{top}","-pix_fmt","rgb24","-f","rawvideo","-"],stdout=subprocess.PIPE)
orb=[]
i=0
while row:=frames.stdout.read(width*height*3):
    pixels=Image.frombytes("RGB",(width,height),row).getdata()
    colored=[n%width for n,(r,g,b) in enumerate(pixels) if g>185 and b<92 and g-r>28]
    if len(colored)>=8: orb.append((i,statistics.mean(colored)+left))
    i+=1
assert frames.wait()==0
assert len(orb)>=4 and max(x for _,x in orb)-min(x for _,x in orb)>25,orb
for name,index in [("orb-before",orb[0][0]),("orb-near-player",orb[-1][0])]:
    subprocess.run(["ffmpeg","-y","-v","error","-i",str(movie),"-vf",f"select=eq(n\\,{index})",
                    "-frames:v","1",str(out/(name+".png"))],check=True)
def level_image(name):
    return Image.open(out/(name+".png")).convert("RGB").crop((w//2-14,h-72,w//2+14,h-57))
def green(image):
    return sum(rgb==(128,255,32) for rgb in image.getdata())
a=level_image("picker-after");b=level_image("picker-level-2")
assert green(a)>0 and green(b)>0 and a.tobytes()!=b.tobytes(),"server did not update the HUD level"
assert green(level_image("watcher-after"))==0,"the observer received somebody else's experience"
print("Saw the moving orb and the server-confirmed experience and level changes on the receiving client only.")
VERIFY
