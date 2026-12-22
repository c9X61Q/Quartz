#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C.UTF-8
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
install=${QUARTZ_MINECRAFT_DIR:-$HOME/.local/share/SJMCL/.minecraft}
jar="$install/versions/1.8.9/1.8.9.jar"
cp="$jar:$(python3 - "${jar%.jar}.json" "$install/libraries" <<'PY'
import json, pathlib, sys
manifest, libraries = map(pathlib.Path, sys.argv[1:])
paths = (libraries / entry["downloads"]["artifact"]["path"]
         for entry in json.loads(manifest.read_text(encoding="utf-8"))["libraries"]
         if "artifact" in entry.get("downloads", {}))
print(":".join(str(path) for path in paths if path.is_file()))
PY
)"
classes=$(mktemp -d)
trap 'rm -rf "$classes"' EXIT
javac -d "$classes" "$root/tests/BreathingOracle.java"
java -cp "$classes:$cp" verify.BreathingOracle | "$build/survival-test" --breathing-oracle
