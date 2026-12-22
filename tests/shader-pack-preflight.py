"""Run with: python3 tests/shader-pack-preflight.py /path/to/separate-build."""

import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile


def main(build):
    quartz = (Path(build) / "quartz").resolve(strict=True)
    supported = "Quartz supports only fullscreen composite*/final passes directly in shaders/."

    with TemporaryDirectory(prefix="quartz-shader-preflight-") as directory:
        work = Path(directory)
        marker = work / "qsb-invoked"
        baker = work / "qsb-probe"
        baker.write_text('#!/bin/sh\n: > "$QUARTZ_TEST_BAKER_MARKER"\nexit 42\n')
        baker.chmod(0o700)
        env = dict(os.environ, LC_ALL="C.UTF-8", QT_QPA_PLATFORM="offscreen",
                   XDG_CONFIG_HOME=str(work / "config"), XDG_DATA_HOME=str(work / "data"),
                   QUARTZ_QSB=str(baker), QUARTZ_TEST_BAKER_MARKER=str(marker))

        def check(name, paths, expected):
            folder = work / name
            for path, data in paths.items():
                file = folder / path
                if path.endswith("/"):
                    file.mkdir(parents=True, exist_ok=True)
                    continue
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_text(data)

            inputs = [folder]
            for order, pairs in enumerate((paths.items(), reversed(paths.items()))):
                archive = work / f"{name}-{order}.zip"
                with ZipFile(archive, "w") as pack:
                    for path, data in pairs:
                        pack.writestr(path, data)
                inputs.append(archive)

            for path in inputs:
                result = subprocess.run([quartz, "--shader-pack", path], cwd=work, env=env,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                        text=True, timeout=10)
                assert result.returncode == 1, (path, result.returncode, result.stdout)
                assert result.stdout.rstrip().endswith(expected), (path, result.stdout)
                assert not marker.exists(), (path, "qsb ran despite preflight rejection")
            print(f"{name}: directory and both ZIP orders match; qsb was not called")

        final = {
            "shaders/final.vsh": "#version 120\nvoid main() { gl_Position = ftransform(); }\n",
            "shaders/final.fsh": "#version 120\nvoid main() { gl_FragColor = vec4(1.0); }\n",
        }
        check("world-layout", {
            "shaders/world-1/composite3.vsh": "",
            "shaders/world-1/nether.gsh": "",
            "shaders/world0/deferred1.fsh": "",
            "shaders/world0/gbuffers_terrain.vsh": "",
            "shaders/world0/shadow.fsh": "",
            "shaders/world0/begin.csh": "",
            "shaders/world0/lib/helper.gsh": "",
            "shaders/dimension.properties": "dimension.world0=minecraft:overworld\n",
            **final,
        }, "Unsupported OptiFine shader pack: dimension directory shaders/world0/, "
           f"shaders/dimension.properties.\n{supported}\n"
           "Unsupported stages declared in shaders/world0/: gbuffers_*, shadow, deferred, begin, compute.")

        check("root-stages", {"shaders/setup.csh": "", "shaders/shadow.fsh": "",
                              "shaders/composite.gsh": "", "shaders/composite.tes": "", **final},
              f"Unsupported OptiFine shader pack.\n{supported}\n"
              "Unsupported stages declared in shaders/: shadow, setup, compute, geometry, tessellation.")

        check("named-dimension", {"shaders/dimension.properties": "dimension.custom=minecraft:overworld\n",
                                  "shaders/custom/final.fsh": "", **final},
              f"Unsupported OptiFine shader pack: shaders/dimension.properties.\n{supported}")

        check("empty-dimension", {"shaders/world1/": "", **final},
              f"Unsupported OptiFine shader pack: dimension directory shaders/world1/.\n{supported}")

        check("pack-settings", {"shaders/shaders.properties": "# comment\n\noldLighting=false\n", **final},
              "Unsupported OptiFine shader pack: shaders/shaders.properties contains pack settings.\n"
              + supported)


if __name__ == "__main__":
    main(sys.argv[1])
