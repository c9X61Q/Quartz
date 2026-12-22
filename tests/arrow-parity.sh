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
paths=(libraries/entry["downloads"]["artifact"]["path"]
       for entry in json.loads(manifest.read_text(encoding="utf-8"))["libraries"]
       if "artifact" in entry.get("downloads",{}))
print(":".join(str(path) for path in paths if path.is_file()))
PY
)"
if [[ ${2:-} == bow ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/ArrowOracle.java"
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/BowOracle.java"
    java -cp "$classes:$cp" verify.ArrowOracle "$classes/fixture" | "$build/arrow-test" --bow
elif [[ ${2:-} == attachments ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/ArrowOracle.java"
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/PlayerArrowOracle.java"
    java -cp "$classes:$cp" verify.ArrowOracle "$classes/fixture" PlayerArrowOracle |
        "$build/arrow-test" --attachments
elif [[ ${2:-} == experience ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{ArrowOracle,ItemDropOracle,ExperienceOracle}.java
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/ExperiencePlayerFixture.java"
    java -Dexperience.fixture="$classes/fixture" -cp "$classes:$cp" verify.ExperienceOracle |
        "$build/experience-test" --vanilla
elif [[ ${2:-} == particles ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{ArrowOracle,ParticleMotionOracle}.java
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/ExperiencePlayerFixture.java"
    java -Dexperience.fixture="$classes/fixture" -cp "$classes:$cp" verify.ParticleMotionOracle |
        "$build/particle-test" --vanilla
elif [[ ${2:-} == item-drops ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{ArrowOracle,ItemDropOracle}.java
    java -cp "$classes:$cp" verify.ItemDropOracle | "$build/item-drop-test" --vanilla
elif [[ ${2:-} == redstone ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{ArrowOracle,RedstoneOracle}.java
    cases="$root/tests/redstone-cases.txt"
    java -cp "$classes:$cp" verify.RedstoneOracle <"$cases" >"$classes/java"
    "$build/redstone-test" --fixture <"$cases" >"$classes/cpp"
    diff -u "$classes/java" "$classes/cpp"
    wc -l <"$classes/java" | xargs printf 'Matched %s Java 1.8.9 redstone records.\n'
elif [[ ${2:-} == components ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/ArrowOracle.java"
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/RedstoneComponentsOracle.java"
    python3 "$root/tests/redstone-component-cases.py" >"$classes/cases"
    java -cp "$classes:$cp" verify.ArrowOracle "$classes/fixture" RedstoneComponentsOracle <"$classes/cases" >"$classes/java"
    "$build/redstone-test" --components <"$classes/cases" >"$classes/cpp"
    diff -u "$classes/java" "$classes/cpp"
    wc -l <"$classes/java" | xargs printf 'Matched %s Java 1.8.9 redstone component records.\n'
elif [[ ${2:-} == tripwire ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/ArrowOracle.java"
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/TripwireOracle.java"
    python3 "$root/tests/tripwire-cases.py" >"$classes/cases"
    java -cp "$classes:$cp" verify.ArrowOracle "$classes/fixture" TripwireOracle <"$classes/cases" >"$classes/java"
    "$build/redstone-test" --tripwire <"$classes/cases" >"$classes/cpp"
    diff -u "$classes/java" "$classes/cpp"
    wc -l <"$classes/java" | xargs printf 'Matched %s Java 1.8.9 tripwire records.\n'
elif [[ ${2:-} == tnt ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{ArrowOracle,TntOracle}.java
    java -cp "$classes:$cp" verify.TntOracle | "$build/tnt-test" --vanilla
elif [[ ${2:-} == bottle ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{ArrowOracle,SnowballOracle}.java
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/BottleOracle.java"
    java -cp "$classes:$cp" verify.SnowballOracle bottle | "$build/snowball-test" --bottle-flight
    java -cp "$classes:$cp" verify.ArrowOracle "$classes/fixture" BottleOracle | "$build/snowball-test" --bottle-impact
elif [[ ${2:-} == dispenser ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/ArrowOracle.java"
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/DispenserOracle.java"
    java -cp "$classes:$cp" verify.ArrowOracle "$classes/fixture" DispenserOracle | "$build/snowball-test" --dispenser
elif [[ ${2:-} == egg ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{ArrowOracle,SnowballOracle}.java
    javac -proc:none -cp "$cp" -d "$classes/fixture" "$root/tests/EggOracle.java"
    java -cp "$classes:$cp" verify.SnowballOracle egg | "$build/snowball-test" --egg-flight
    java -cp "$classes:$cp" verify.ArrowOracle "$classes/fixture" EggOracle | "$build/snowball-test" --egg-impact
elif [[ ${2:-} == snowball ]]; then
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/"{ArrowOracle,SnowballOracle}.java
    java -cp "$classes:$cp" verify.SnowballOracle | "$build/snowball-test" --vanilla
else
    javac -proc:none -cp "$cp" -d "$classes" "$root/tests/ArrowOracle.java"
    java -cp "$classes:$cp" verify.ArrowOracle | "$build/arrow-test" --vanilla
fi
