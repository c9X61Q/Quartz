#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C.UTF-8
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
install=${QUARTZ_MINECRAFT_DIR:-$HOME/.local/share/SJMCL/.minecraft}
jar="$install/versions/1.8.9/1.8.9.jar"
classes=$(mktemp -d)
trap 'rm -rf "$classes"' EXIT
cp="$jar:$(python3 - "${jar%.jar}.json" "$install/libraries" <<'PY'
import json, pathlib, sys
manifest, libraries=map(pathlib.Path,sys.argv[1:])
entries=json.loads(manifest.read_text(encoding="utf-8"))["libraries"]
paths=(libraries/entry["downloads"]["artifact"]["path"] for entry in entries
       if "artifact" in entry.get("downloads",{}))
print(":".join(str(p) for p in paths if p.is_file()))
PY
)"
javac -proc:none -d "$classes" "$root/tests/CreatureOracle.java"
java -cp "$classes:$cp" verify.CreatureOracle | "$build/animal-behavior-test" --creature-registry
