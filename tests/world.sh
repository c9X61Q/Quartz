#!/bin/bash
set -euo pipefail
export QT_QPA_PLATFORM=xcb
./quartz &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
win=$(timeout 6 xdotool search --sync --onlyvisible --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .3
xdotool mousemove --window "$win" 427 235 click 1
sleep .25
xdotool mousemove --window "$win" 565 398 click 1
sleep .25
xdotool mousemove --window "$win" 425 246 click --repeat 2 1
sleep .25
xdotool mousemove --window "$win" 270 443 click 1
sleep .4
xdotool key F3 key 6
sleep .3
sleep .2
import -window "$win" flat.png
xdotool click 3
sleep .3
import -window "$win" placed.png
xdotool click 1
sleep 2.2
import -window "$win" removed.png
xdotool keydown w keydown space
sleep .3
import -window "$win" moving.png
xdotool keyup w keyup space
sleep .8
import -window "$win" landed.png
xdotool key Escape
sleep .2
import -window "$win" pause.png
compare -metric AE flat.png removed.png null:
if compare -metric AE flat.png placed.png null:; then exit 1; fi
if compare -metric AE flat.png moving.png null:; then exit 1; fi

# Grass top must be biome tinted across the whole near field, without grey stripes.
convert flat.png -crop 300x110+70+280 +repage -fx 'g>r && g>b ? 1 : 0' -format '%[fx:mean]' info: |
    awk 'END {print " tinted grass fraction:",$1; if ($1+0 < 0.97) exit 1}'
