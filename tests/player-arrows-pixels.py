"""Check the bright, neutral fletching against the same pose without arrows."""
from pathlib import Path
import sys
from PIL import Image

out, mode = Path(sys.argv[1]), sys.argv[2]


def fletching(name, area):
    with Image.open(out / (name + ".png")) as frame:
        w, h = frame.size
        x0, y0, x1, y1 = area
        crop = frame.convert("RGB").crop((w//2 + x0, h//2 + y0, w//2 + x1, h//2 + y1))
        pixels = crop.get_flattened_data() if hasattr(crop, "get_flattened_data") else crop.getdata()
        return sum(min(rgb) >= 190 and max(rgb) - min(rgb) <= 8 for rgb in pixels)


# Survival inventory preview: 50×67 GUI pixels at scale 2; exclude the GUI rim.
box = (-122, -148, -26, -20)
seen = False
for x in (170, 354, 560):
    hit = fletching(f"inventory-hit-{x}", box)
    if mode == "local":
        bare = fletching(f"inventory-reopened-{x}", box)
    else:
        bare = fletching(f"inventory-before-{x}", box)
        decayed = fletching(f"inventory-decayed-{x}", box)
        assert decayed == bare, (x, decayed, bare)
    seen |= hit > bare + 2
assert seen, "No fletching appeared in any of the three inventory poses"
if mode == "multiplayer":
    for view in ("remote", "f5"):
        box = (-62, -70, 65, 74)  # Exclude the HUD and floor.
        before, hit, decayed = (fletching(f"{view}-{s}", box) for s in ("before", "hit", "decayed"))
        assert hit >= max(before, decayed) + 12, (view, before, hit, decayed)
print("Verified visible fletching and removal in", mode, "for", out.name)
