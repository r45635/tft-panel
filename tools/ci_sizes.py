#!/usr/bin/env python3
"""Image sizes for the CI (.github/workflows/build.yml), standard library only.

    ci_sizes.py measure OUT.json [DIR]      DIR/<env>/firmware.bin of each board against its OTA slot
                                            (default DIR: .pio/build)
    ci_sizes.py report NEW.json [BASE.json] markdown table into $GITHUB_STEP_SUMMARY (or stdout),
                                            annotations on stdout; exit 1 if an image overflows

What goes over the air is firmware.bin, so that is what is measured; the slot is the first app
partition of the table the board's environment names in platformio.ini (the figures
docs/ROADMAP.md uses). The CrowPanel decides what the firmware can still grow, so it alone warns
when its free space drops under WARN_FREE.
"""
import configparser
import csv
import json
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BOARDS = ["crowpanel7", "waveshare-p4-7b", "p4-s070-wba"]
TIGHT_BOARD = "crowpanel7"
WARN_FREE = 64 * 1024


def app_slot(partitions: Path) -> int:
    rows = (r for r in csv.reader(partitions.read_text().splitlines())
            if r and not r[0].lstrip().startswith("#"))
    for row in rows:
        cells = [c.strip() for c in row]
        if len(cells) >= 5 and cells[1] == "app":
            return int(cells[4], 0)
    raise SystemExit(f"{partitions}: no app partition")


def partitions_of(env: str) -> Path:
    ini = configparser.ConfigParser(interpolation=None, inline_comment_prefixes=(";",))
    ini.read(ROOT / "platformio.ini")
    name = ini.get(f"env:{env}", "board_build.partitions", fallback=None) \
        or ini.get("env", "board_build.partitions", fallback=None)
    if not name:
        raise SystemExit(f"platformio.ini: no partition table for {env}")
    return ROOT / name


def measure(out: Path, build: Path = ROOT / ".pio" / "build") -> None:
    sizes = {}
    for env in BOARDS:
        image = build / env / "firmware.bin"
        if not image.is_file():
            raise SystemExit(f"{image}: missing (did the build run?)")
        sizes[env] = {"image": image.stat().st_size, "slot": app_slot(partitions_of(env))}
    out.write_text(json.dumps(sizes, indent=2) + "\n")
    print(json.dumps(sizes, indent=2))


def signed(n: int) -> str:
    return f"{n:+,}" if n else "0"


def report(new: dict, base: dict | None) -> tuple[str, list[str], bool]:
    """Returns the markdown table, the annotation lines and whether an image overflows."""
    lines = ["### Firmware images", "",
             "| Board | Image (B) | Slot (B) | Free (B) | Used | vs main (B) |",
             "|---|--:|--:|--:|--:|--:|"]
    notes, overflow = [], False
    for env, s in new.items():
        free = s["slot"] - s["image"]
        delta = "—"
        if base and env in base:
            delta = signed(s["image"] - base[env]["image"])
        lines.append(f"| `{env}` | {s['image']:,} | {s['slot']:,} | {free:,} | "
                     f"{100 * s['image'] / s['slot']:.1f} % | {delta} |")
        if free < 0:
            overflow = True
            notes.append(f"::error::{env}: the image is {-free:,} B larger than its OTA slot")
        elif env == TIGHT_BOARD and free < WARN_FREE:
            notes.append(f"::warning::{env}: {free:,} B left in the OTA slot "
                         f"(under {WARN_FREE // 1024} KB, see docs/ROADMAP.md, flash headroom)")
    if base is None:
        lines += ["", "_No size from main to compare with._"]
    return "\n".join(lines) + "\n", notes, overflow


def main(argv: list[str]) -> int:
    if len(argv) >= 2 and argv[0] == "measure":
        measure(Path(argv[1]), Path(argv[2]) if len(argv) > 2 else ROOT / ".pio" / "build")
        return 0
    if len(argv) >= 2 and argv[0] == "report":
        new = json.loads(Path(argv[1]).read_text())
        base_path = Path(argv[2]) if len(argv) > 2 else None
        base = json.loads(base_path.read_text()) if base_path and base_path.is_file() else None
        table, notes, overflow = report(new, base)
        summary = os.environ.get("GITHUB_STEP_SUMMARY")
        if summary:
            with open(summary, "a") as f:
                f.write(table)
        print(table)
        for n in notes:
            print(n)
        return 1 if overflow else 0
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
