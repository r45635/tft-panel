# Enclosure and desk stand — VIEWE ESP32-P4 7" (UEP4S070H1024V600C-WB-C)

A two-part case (front shell + back cover, four screws) and a separate desk cradle the closed case
stands in, leaning back 18°. The UART USB-C (power and console) comes out of the right side, seen
from the front; BOOT and RESET can be pushed with a pin through two holes above it.

Everything is parametric in [`case.scad`](case.scad) (OpenSCAD 2025 or later; the `manifold`
backend renders it in seconds).

## Status (2026-12-12)

Printed on a Bambu Lab P1S (PLA, AMS) and fitted on the maintainer's board: `fit`, `front`,
`back`, `monolith` and the two-colour nameplate. The board drops in, its holes meet the pillars,
the active area is centred in the window and the glass sits flat; the back cover closes over the
back's components with the estimates below, which therefore hold for this unit. One change came
after those prints and has not been printed yet: the UART USB-C opening was widened from 13 x 7.5
to 14.5 x 8.5 mm (`usb_open_w`, `usb_open_h`), because a cable with a thicker overmould only just
went in; the back cover's notch beside it follows (`back.stl` and `fit.stl` changed with it). The
four M3 x 16 countersunk screws bite well in the 2.6 mm pilots and hold the board firmly. The
plain `stand` has not been printed.

## Measure first

The outline, mounting holes, glass and active area come from VIEWE's spec (see
[`docs/HARDWARE.md`](../../docs/HARDWARE.md#viewe-esp32-p4-7-s070-jd9165-working-2026-11-14)). The
values marked `MEASURE` in `case.scad` are estimates from the spec's photos. Check them with
calipers, in this order of importance:

| Parameter | What to measure | Estimate |
|---|---|---|
| `glass_to_pcb` | glass front surface → PCB front surface, at a corner | 5.3 mm |
| `back_clear` | tallest part on the back of the PCB (+ ~1 mm) | 8.0 mm |
| `hole_d` | corner hole diameter (M3 or M2.5?) | 3.2 mm |
| `pcb_t` | PCB thickness | 1.6 mm |
| `glass_x`, `glass_y` | PCB left / bottom edge → glass edge, seen from the front | 8.0 / 2.4 mm |
| `usb_uart_y`, `reset_y`, `boot_y` | PCB bottom edge → centre of the UART USB-C / RESET / BOOT | 53.7 / 64.2 / 73.0 mm |

Then print `fit` first (the bezel and pillars only, ~20 min): the board should drop in with its
glass resting on the bezel and its four holes on the pillars, with the active area centred in
the window.

## Build

```bash
for p in fit front back stand monolith plate_base plate_white_all; do openscad --backend=manifold -D "part=\"$p\"" -o stl/$p.stl case.scad; done
openscad -D 'part="assembly"' case.scad          # look at it, in the GUI
```

## Print (Bambu Lab, 0.4 mm nozzle)

| Part | Orientation | Notes |
|---|---|---|
| `front.stl` | screen face down, as exported | no supports (45° window chamfer, 13 mm bridge over the USB-C) |
| `back.stl` | outside face down, as exported | no supports |
| `stand.stl` | on its side profile, as exported (120 mm tall) | no supports; 15 % infill is plenty |

PETG or PLA, 0.2 mm layers, 3 walls. Matte black PLA hides the bezel best around a bright screen.

## The monolith stand (multi-colour, AMS)

The finer stand: a low black block the width of the case (194 x 85 x 32 mm, edges chamfered), the
screen plugged 11 mm into its top and leaning back 18°, and a nameplate in its sloping front with
the TFT Panel mark and name inlaid flush in white.

- `monolith.stl` — one colour (black), flat on its base as exported, no supports. Four pockets
  underneath take 10 mm self-adhesive felt or rubber feet.
- `plate_base.stl` + `plate_white_all.stl` — the nameplate, printed **face down** on the textured
  PEI plate, which gives its face a fine matte grain. In Bambu Studio, import the two files at once
  and answer **Yes** to "load as a single object with multiple parts", and **No** to "Object too
  small" (Yes scales the part by 25.4, as if it were in inches). Then add the white filament to the
  project and, in the object list, right-click each part (not the object above them, which changes
  every part) → *Change filament*: `plate_base` black, `plate_white_all` white. For the mark's level
  bars in another colour (the brand's green), import `plate_white.stl` + `plate_accent.stl` instead
  of `plate_white_all.stl`. The inlay is 5 layers deep, so only the first 5 layers change colour:
  about 20 min and 7 g, most of the white going to the prime tower.
- Press the plate into its recess (0.2 mm all round: a shadow line); a drop of glue or a strip of
  thin double-sided tape keeps it there.

## Assemble

4 × M3 × 16 mm countersunk screws (DIN 965 / ISO 7046). Lay the board in the front shell, glass
down, put the back cover on, and drive the screws through cover → post → PCB into the pillars:
self-tapping in the printed pilots (2.6 mm), or set M3 heat-set inserts in the pillars first and
reprint with `pilot_d = 4.0`. Tighten until snug only: the board is clamped between the posts and
the pillars, and the glass must not be pressed against the bezel.
