"""Compare Mellow's live attachments with the regular renderer at the same pose."""
import argparse
import re
from pathlib import Path

import numpy as np
from PIL import Image

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("mellow", type=Path)
parser.add_argument("reference", type=Path)
parser.add_argument("--mellow-frame", type=int, default=1)
parser.add_argument("--require-water", action="store_true")
args = parser.parse_args()
width, height = 1920, 1080


def capture(root, index, kind):
    log = (root / "client.log").read_text()
    backend = re.search(r"Graphics backend: (OpenGL|Vulkan) \"([^\"]+)\"", log)
    assert backend, root
    trace = re.search(
        rf'Scene capture "[^"]+/{index}" {kind} QSize\({width}, {height}\) chunks (\d+) '
        r"eye QVector3D\(([^)]+)\) yaw (\S+) pitch (\S+)", log)
    assert trace, (root, index, kind)
    chunks, xyz, yaw, pitch = trace.groups()
    with Image.open(root / str(index) / "screen.png") as screen:
        assert screen.size == (width, height)
    return backend.groups(), int(chunks), (
        *map(float, xyz.split(",")), float(yaw), float(pitch))


def read(directory, name, bottom_up, channels=1, fmt=np.float32):
    data = np.fromfile(directory / (name + ".raw"), dtype=fmt)
    shape = (height, width) if channels == 1 else (height, width, channels)
    data = data.reshape(shape)
    assert np.isfinite(data).all(), name
    return data[::-1] if bottom_up else data


device, count, pose = capture(args.mellow, args.mellow_frame, "mellow")
ref_device, ref_count, ref_pose = capture(args.reference, 1, "reference")
assert device == ref_device and count == ref_count, (device, count, ref_device, ref_count)
assert np.max(np.abs(np.subtract(pose, ref_pose))) <= .001, (pose, ref_pose)
bottom_up = device[0] == "OpenGL"
mellow = args.mellow / str(args.mellow_frame)
reference = args.reference / "1"
opaque = read(mellow, "opaque-depth", bottom_up)
world = read(mellow, "world-depth", bottom_up)
regular = read(reference, "reference-depth", bottom_up)
# Both renderers use the same camera projection, but the regular renderer
# reserves [0,.09] for the hand; the harness hides the hand and HUD with F1.
regular = np.clip((regular - .1) / .9, 0, 1)
assert np.min(opaque) >= 0 and np.max(opaque) <= 1
assert np.min(world) >= 0 and np.max(world) <= 1
regular_color = read(reference, "reference-color", bottom_up, 4, np.uint8)
opaque_color = read(mellow, "opaque-color", bottom_up, 4, np.float16)
deferred = read(mellow, "deferred-color", bottom_up, 4, np.float16)
world_color = read(mellow, "world-color", bottom_up, 4, np.float16)
assert np.std(regular_color[:, :, :3]) > 3
geometry = opaque < 1 - 1e-6
miss = (regular < 1 - 1e-6) & ~geometry
exposed = opaque > regular + 2e-5
closer = opaque + 2e-5 < regular  # foliage displacement and cutout differences
water = world + 1e-6 < opaque
behind = world > opaque + 1e-6
changed = np.max(np.abs(world_color[:, :, :3] - deferred[:, :, :3]), axis=2) > .002
sky = ~geometry
assert .05 < geometry.mean() < .99, "need terrain and sky in the view"
assert np.count_nonzero(sky & np.any(deferred[:, :, :3] != opaque_color[:, :, :3], axis=2)) > 1000

rgb = np.zeros((height, width, 3), dtype=np.uint8)
rgb[geometry] = (85, 85, 85)
rgb[water & changed] = (45, 115, 230)
rgb[closer] = (255, 190, 0)
rgb[exposed] = (255, 40, 20)
rgb[miss | behind] = (255, 10, 200)
Image.fromarray(rgb).save(mellow / "occlusion-map.png")
print(f"{device[0]}, {count} chunks, eye/yaw/pitch {pose}")
print(f"surface coverage {geometry.mean():.3%}; missing {miss.sum()}; farther {exposed.sum()}; "
      f"closer {closer.sum()}; water changed {np.count_nonzero(water & changed)}; "
      f"water behind {behind.sum()}")
assert miss.mean() < .001, "terrain pixels missing where regular geometry was visible"
assert exposed.mean() < .001, "far geometry replaced near terrain"
assert not np.any(behind), "the translucent pass overwrote nearer opaque depth"
if args.require_water:
    assert np.count_nonzero(water & changed) > 1000, "no visible water with its own depth and color"
if args.mellow_frame == 1 and (args.mellow / "3").is_dir():
    _, _, moved = capture(args.mellow, 2, "mellow")
    _, _, moved_plain = capture(args.mellow, 3, "plain")
    assert np.linalg.norm(np.subtract(pose[:3], moved[:3])) > 1, (pose, moved)
    assert moved == moved_plain, (moved, moved_plain)
