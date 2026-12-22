#!/usr/bin/env bash
set -euo pipefail
# Usage: tests/worldgen-oracle.sh 0 default 0 0 -1 largeBiomes -8 32 > chunks.bin
root=$(cd "$(dirname "$0")/.." && pwd)
install=${QUARTZ_MINECRAFT_DIR:-$HOME/.local/share/SJMCL/.minecraft}
jar="$install/versions/1.8.9/1.8.9.jar"
manifest="${jar%.jar}.json"
classes=$(mktemp -d)
trap 'rm -rf "$classes"' EXIT
cp="$jar:$(python3 - "$manifest" "$install/libraries" <<'PY'
import json, pathlib, sys
manifest, libraries=map(pathlib.Path,sys.argv[1:])
with manifest.open(encoding="utf-8") as file:
    libraries_json=json.load(file)["libraries"]
paths=(libraries/entry["downloads"]["artifact"]["path"] for entry in libraries_json
       if "artifact" in entry.get("downloads",{}))
print(":".join(map(str,(path for path in paths if path.is_file()))))
PY
)"
export LC_ALL=C.UTF-8
if [[ ${1:-} == --spring-callbacks ]]; then
    shift
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{SpringOracle,PopulationOracle,DecorationOracle}.java
    java -cp "$classes:$cp" verify.SpringOracle "$classes" "$@"
elif [[ ${1:-} == --population-springs || ${1:-} == --population-creatures || ${1:-} == --population-desert-pyramids || ${1:-} == --population-jungle-temples || ${1:-} == --population-frost ]]; then
    stage=$1
    shift
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{SpringOracle,PopulationOracle,DecorationOracle}.java
    java -Xmx1g -XX:-OmitStackTraceInFastThrow -cp "$classes:$cp" verify.PopulationOracle "$stage" "$classes" "$@"
elif [[ ${1:-} == --ores || ${1:-} == --lakes || ${1:-} == --dungeons || ${1:-} == --decoration || ${1:-} == --decoration-tail ]]; then
    if [[ $1 == --ores ]]; then shift; fi
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{SpringOracle,PopulationOracle,DecorationOracle}.java
    java -XX:-OmitStackTraceInFastThrow -cp "$classes:$cp" verify.PopulationOracle "$@"
else
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/WorldgenOracle.java"
    java -cp "$classes:$cp" verify.WorldgenOracle "$@"
fi
