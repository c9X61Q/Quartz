#!/bin/bash
set -euo pipefail
jar=${1:-"$HOME/.local/share/SJMCL/.minecraft/versions/1.8.9/1.8.9.jar"}
build=${2:-build}
javac -proc:none -d "$build" "$(dirname "$0")/BoxOracle.java"
java -cp "$build:$jar" verify.BoxOracle > "$build/parity.bin"
"$build/motion-test" "$build/parity.bin"
