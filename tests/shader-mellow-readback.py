"""Verify shader-mellow.sh's GPU captures for one wet or dry run (requires NumPy)."""

from pathlib import Path
import sys

import numpy as np


def check(path, backend, mode, match=None):
    for run, (w, h) in enumerate(((854, 480), (854, 480), (640, 360), (640, 360)), 1):
        def read(name, depth=False):
            raw = np.fromfile(path / f"{run}-{name}.raw", dtype="<f4" if depth else "<f2")
            data = raw.reshape((h, w) if depth else (h, w, 4))
            if backend == "opengl":
                data = data[::-1]  # OpenGL native rows start at the lower left.
            data = data if depth else data[:, :, :3]
            assert np.isfinite(data).all(), (run, name)
            return data.astype(np.float32)

        opaque = read("depth-opaque", depth=True)
        if match is not None and run == 3:  # HUD and the first-person hand are hidden.
            other = np.fromfile(match / f"{run}-depth-opaque.raw", dtype="<f4").reshape(h, w)[::-1]
            assert (np.abs(opaque - other) > 2.5e-5).mean() < .005, "opaque silhouettes disagree between APIs"
        translucent = read("depth-world", depth=True)
        assert ((opaque >= 0) & (opaque <= 1)).all()
        assert (opaque[:h // 5] == 1).mean() > .98, "sky depth flipped or not cleared"
        assert (opaque[-h // 5:] < .9999).mean() > .98, "terrain depth flipped or missing"
        assert not (translucent > opaque + 1e-5).any(), "water occluded nearer geometry"
        water = translucent < opaque - 1e-5
        water_color = np.max(np.abs(read("scene-color0") - read("deferred1")), axis=2) > .005
        if mode == "wet":
            assert water.mean() > .1 and water[:h // 3].sum() == 0
            assert water_color[water].mean() > .98 and water_color[~water].mean() < .005
        else:
            assert np.array_equal(translucent, opaque) and not water_color.any()

        bloom = {i: read(f"bloom{i}") for i in range(2, 7)}
        assert all(np.count_nonzero(image.max(axis=2) > .002) > 1000 for image in bloom.values())
        for i in (5, 6):
            rgb = bloom[i] - bloom[i - 2]  # Same destination before this additive pass.
            increased = rgb.max(axis=2) > .002
            assert increased.sum() > 1000 and not (rgb < -.002).any()
            # Both tiles are in the lower-left half, covering only parts of their destination.
            assert (rgb[:h // 3] == 0).all() and (rgb[:, w * 3 // 4:] == 0).all()

        assert not read("history-reset").any()
        previous = read("history-prev")
        assert previous.max() > .1 and np.array_equal(previous, read("history-in"))
        np.testing.assert_allclose(read("history-color4"), read("composite7"), atol=.002, rtol=0)
        print(f"{backend} {mode}, run {run}, {w}x{h}: {water.sum()} water depth pixels; "
              "color blend, bloom tiles and two frames of history verified")


if __name__ == "__main__":
    directory, backend, mode, *match = sys.argv[1:]
    assert backend in ("opengl", "vulkan") and mode in ("wet", "dry")
    assert not match or (len(match) == 1 and backend == "vulkan"), "reference must be an OpenGL trace directory"
    check(Path(directory), backend, mode, Path(match[0]) if match else None)
