#!/usr/bin/env bash
# xvfb-run -a bash tests/tnt-ui.sh build opengl OUT
set -euo pipefail
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
work=$(mktemp -d)
pid=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
save="$XDG_DATA_HOME/Quartz/Game/saves/Tnt/world.json"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
cat >"$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONFIG'
[General]
language=en_US
guiScale=2
distance=2
bobbing=false
particles=0
CONFIG
python3 - "$save" <<'PY'
import json,sys
tnt,bedrock,chest,flint,diamond=313,10,192,349,118
# Aim from y=5.62 above a low shield. A bedrock floor supports both
# charges; the blast should remove the chest at their side and spill loot.
edits=[[x,4,z,bedrock] for x in range(46,53) for z in range(51,56)]
edits.extend([[48,5,52,tnt],[49,5,52,tnt],[50,5,52,chest],[47,5,52,3]])
world=dict(format=1,name='Tnt',seed='91',generator='flat',mode=0,difficulty=2,
           doMobSpawning=False,dayTime=6000,doDaylightCycle=False,
           position=[48.5,4,48.5],spawn=[48.5,4,48.5],yaw=0,pitch=0,
           inventory=[[flint,1,0]]+[[0,0,0]]*35,
           armor=[[id,1,0,[[3,4]]] for id in (144,145,146,147)],
           edits=edits,chests=[[50,5,52,2,[[diamond,3,0]]+[[0,0,0]]*26]],
           drops=[[[9,1,0],48.5,5.3,53.5,0,0,0,0]])
with open(sys.argv[1],'w') as f: json.dump(world,f)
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
    for _ in {1..100}; do
        if [[ $(grep -c 'Graphics backend:' "$out/game.log" || true) -gt $seen ]]; then
            sleep .45
            import -window "$win" "$out/$1.png"
            return
        fi
        kill -0 "$pid"
        sleep .12
    done
    echo "No rendered frame for $1" >&2
    return 1
}
save_exit() {
    xdotool key Escape
    sleep .35
    click 427 297
    cp "$save" "$out/$1.json"
}
open_world before
xdotool click 3
sleep .85
save_exit primed
python3 - "$out/primed.json" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
assert w['inventory'][0]==[349,1,1],w['inventory'][0]
assert len(w['primedTnt'])==1,w['primedTnt']
assert 0 < w['primedTnt'][0][6] < 80,w['primedTnt']
PY
open_world resumed
# Capture a sequence across the explosion; consecutive frames avoid relying
# on a single screenshot to land on an animation visible for a few ticks.
sleep 2.3
for i in {1..12}; do
    import -window "$win" "$out/blast-$i.png"
    sleep .08
done
sleep 1.5
save_exit resolved
python3 - "$out" <<'PY'
import json,sys
from pathlib import Path
path=Path(sys.argv[1])
a,b=(json.loads((path/(name+'.json')).read_text()) for name in ('primed','resolved'))
assert 0<b['health']<a['health'],(a['health'],b['health'])
assert b['inventory'][0]==a['inventory'][0],b['inventory'][0]
assert not b['primedTnt'] and not b['chests'],(b['primedTnt'],b['chests'])
blocks={tuple(row[:3]):row[3] for row in b['edits']}
assert all(not blocks.get((x,5,52),0) for x in (47,48,49,50)),blocks
assert all(blocks[(x,4,52)]==10 for x in (47,48,49,50)),blocks
assert not any(d[0][0]==9 for d in b['drops']),b['drops']
assert any(armor[2]>0 for armor in b['armor']),b['armor']
print('Chain survived reopening. Health:',a['health'],'->',b['health'],
      'blast wore armor and destroyed the exposed item entity.')
PY
# Replay the same saved first charge without the second TNT. The first blast
# must spill the chest without destroying the items it just spawned; a
# second blast is allowed to destroy those same items during a real chain.
python3 - "$out/primed.json" "$save" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
w['edits']=[b for b in w['edits'] if b[:3]!=[49,5,52]]
with open(sys.argv[2],'w') as f: json.dump(w,f)
PY
open_world single
sleep 4.5
save_exit single-resolved
python3 - "$out/single-resolved.json" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
assert not w['chests'],w['chests']
assert sum(d[0][1] for d in w['drops'] if d[0][0]==118)==3,w['drops']
print('One blast spilled all 3 diamonds without damaging the fresh container drops.')
PY
