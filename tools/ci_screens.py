#!/usr/bin/env python3
"""Simulator screens of a pull request against main's (.github/workflows/build.yml). Pillow.

    ci_screens.py NEW_DIR BASE_DIR OUT_DIR

The simulator draws the same screen byte for byte from one run to the next, so any difference is
the change's doing. Each changed screen gets OUT_DIR/<name>.png: before | after | the after
picture dimmed with every changed pixel in magenta. The summary (markdown) goes to
$GITHUB_STEP_SUMMARY (or stdout); one annotation names the changed screens. Informative only:
exits 0 whatever changed, 1 only on a broken input.
"""
import os
import sys
from pathlib import Path

from PIL import Image, ImageChops

GAP = 12
MAGENTA = (255, 0, 200)


def changed_mask(a: Image.Image, b: Image.Image) -> Image.Image:
    """1-bit-like L image: 255 where the two RGB pictures differ."""
    diff = ImageChops.difference(a.convert("RGB"), b.convert("RGB")).convert("L")
    return diff.point(lambda v: 255 if v else 0)


def triptych(before: Image.Image, after: Image.Image, mask: Image.Image) -> Image.Image:
    w, h = after.size
    shown = Image.blend(Image.new("RGB", (w, h)), after.convert("RGB"), 0.35)
    shown.paste(Image.new("RGB", (w, h), MAGENTA), mask=mask)
    out = Image.new("RGB", (3 * w + 2 * GAP, h), (40, 40, 40))
    for i, img in enumerate((before.convert("RGB"), after.convert("RGB"), shown)):
        out.paste(img, (i * (w + GAP), 0))
    return out


def compare(new: Path, base: Path, out: Path) -> dict:
    """{'changed': [(name, pixels)], 'resized': [...], 'added': [...], 'removed': [...], 'same': n}"""
    names_new = {p.name for p in new.glob("*.png")}
    names_base = {p.name for p in base.glob("*.png")}
    result = {"changed": [], "resized": [], "added": sorted(names_new - names_base),
              "removed": sorted(names_base - names_new), "same": 0}
    for name in sorted(names_new & names_base):
        if (new / name).read_bytes() == (base / name).read_bytes():
            result["same"] += 1
            continue
        with Image.open(base / name) as b, Image.open(new / name) as a:
            if a.size != b.size:
                result["resized"].append(name)
                continue
            mask = changed_mask(b, a)
            pixels = mask.histogram()[255]
            if pixels == 0:             # same pixels, other bytes (encoder): not a change
                result["same"] += 1
                continue
            out.mkdir(parents=True, exist_ok=True)
            triptych(b, a, mask).save(out / name)
            result["changed"].append((name, pixels))
    return result


def summary(r: dict) -> str:
    lines = ["### Simulator screens against main", ""]
    if not (r["changed"] or r["resized"] or r["added"] or r["removed"]):
        return "\n".join(lines + [f"All {r['same']} pictures identical to main's.", ""])
    lines.append(f"{r['same']} identical. Changed pictures are in the `simulator-changes` "
                 "artifact (before | after | changed pixels in magenta).")
    lines.append("")
    for name, px in r["changed"]:
        lines.append(f"- changed: `{name}` ({px:,} pixels)")
    lines += [f"- size changed: `{n}`" for n in r["resized"]]
    lines += [f"- new: `{n}`" for n in r["added"]]
    lines += [f"- gone: `{n}`" for n in r["removed"]]
    return "\n".join(lines + [""])


def main(argv: list[str]) -> int:
    if len(argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    new, base, out = (Path(a) for a in argv)
    if not any(new.glob("*.png")):
        print(f"{new}: no pictures", file=sys.stderr)
        return 1
    if not base.is_dir():
        text = "### Simulator screens against main\n\n_No pictures from main to compare with._\n"
        r = None
    else:
        r = compare(new, base, out)
        text = summary(r)
    path = os.environ.get("GITHUB_STEP_SUMMARY")
    if path:
        with open(path, "a") as f:
            f.write(text)
    print(text)
    if r:
        touched = [n for n, _ in r["changed"]] + r["resized"] + r["added"] + r["removed"]
        if touched:
            print(f"::notice::{len(touched)} simulator picture(s) differ from main: "
                  + ", ".join(touched))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
