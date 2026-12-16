// Enclosure + desk stand for the VIEWE ESP32-P4 7" board (UEP4S070H1024V600C-WB-C, env p4-s070-wba).
//
// Three printed parts:
//   front  — front shell: bezel with the screen window, side walls, four pillars the board screws onto
//   back   — back cover: closes the shell, presses the board from behind, vents
//   stand  — plain desk cradle the closed case leans in (the case lifts out)
//   monolith — the finer desk stand: a low black block the width of the case, the screen plugged into
//              its top, a nameplate inlaid in its sloping front
//   plate_base, plate_white, plate_accent — that nameplate, three bodies of one multi-colour print
//              (black plate, white mark and name, the mark's level bars: white or green);
//              plate_white_all = white mark, name and bars in one body, for a black + white print
//   fit    — a thin slice of the front shell (bezel + pillars) to check the fit in ~20 min first
//   assembly — everything in place, for looking at, not for printing
// Export one part:  openscad -D 'part="front"' -o front.stl case.scad
//
// Hardware: 4 x M3 x 16 mm countersunk screws (DIN 965 / ISO 7046), self-tapping into the pillars
// (or M3 heat-set inserts in the pillars with pilot_d = 4.0). The heads sit flush with the back.
//
// Axes ("device frame"): seen from the front, x to the right, y up, z towards the viewer; the back
// cover's outside face is z = 0. Every position below is given as seen from the front. The front shell
// is turned over for printing (screen face down); the back cover prints as it is (outside face down).
//
// Values marked SPEC come from the vendor's module spec V2.0 and the glass's drawing (docs/HARDWARE.md).
// Values marked MEASURE are estimates from the spec's photos: check them with calipers before printing
// anything but the fit test.

part = "assembly"; // [front, back, stand, monolith, plate_base, plate_white, plate_accent, plate_white_all, fit, assembly]

use <../../assets/fonts/NotoSans-600.ttf>   // the brand font (the TFT Panel wordmark)

/* ---------- board ---------- */
pcb_w = 181.0;        // SPEC
pcb_h = 105.5;        // SPEC
pcb_t = 1.6;          // MEASURE: PCB thickness at an edge
hole_dx = 174.0;      // SPEC: centre to centre
hole_dy = 98.0;       // SPEC
hole_d = 3.2;         // MEASURE: corner hole diameter (3.2 = M3; if ~2.7 use M2.5 and screw_d = 2.5)

glass_w = 164.9;      // SPEC: LCD module outline
glass_h = 100.0;      // SPEC
glass_x = 8.0;        // MEASURE: PCB left edge -> glass left edge, seen from the front
glass_y = 2.4;        // MEASURE: PCB bottom edge -> glass bottom edge
glass_to_pcb = 5.3;   // MEASURE: glass front surface -> PCB front surface (glass is 4.83 SPEC + tape)

aa_w = 154.21;        // SPEC: active area
aa_h = 85.92;         // SPEC
aa_x = 3.8;           // SPEC (reference value): glass left edge -> active area
aa_y = 9.2;           // SPEC: glass bottom edge (FPC side) -> active area

back_clear = 8.0;     // MEASURE: tallest part on the back of the PCB + margin (USB-C, PH2.0 sockets, C6 module)

// Right edge, seen from the front (the spec's photos show the back, so they are mirrored):
// RS485 at the top, then BOOT, RESET, then USB-C UART, USB2, USB3. Only UART (power + console) is opened.
usb_uart_y = 53.7;    // MEASURE: PCB bottom edge -> centre of the UART USB-C
usb_z = 1.6;          // MEASURE: PCB back surface -> centre of the USB-C opening
reset_y = 64.2;       // MEASURE: PCB bottom edge -> RESET button centre
boot_y = 73.0;        // MEASURE: PCB bottom edge -> BOOT button centre
button_z = 1.8;       // MEASURE: PCB back surface -> button centre
fpc_x0 = 115;         // MEASURE: the glass FPC folds round the bottom edge between these x
fpc_x1 = 165;

/* ---------- case ---------- */
wall = 2.2;
front_t = 1.6;        // bezel thickness in front of the glass
back_t = 2.2;
gap = 0.4;            // clearance round the PCB
win_margin = 1.0;     // window = active area + this on each side (the glass border is >= 3.8 mm)
corner_r = 4.0;
pillar_d = 6.5;
screw_d = 3.0;        // M3
pilot_d = 2.6;        // self-tapping M3 in PLA/PETG; 4.0 for an M3 heat-set insert
head_d = 6.0;         // countersunk head diameter (M3)
lip_h = 1.6;          // back cover lip that sits inside the walls
lip_gap = 0.25;
usb_open_w = 14.5;    // USB-C plug overmold: 13 x 7.5 was just enough on the first print (2026-12-11)
usb_open_h = 8.5;
button_hole_d = 3.0;  // push BOOT/RESET with a pin

/* ---------- stand ---------- */
stand_w = 120;        // along the case's long edge, centred
tilt = 18;            // degrees the screen leans back from vertical
stand_depth = 95;
stand_base_h = 5;
lip_front_h = 8;      // front lip in front of the bottom edge (the window starts ~13 mm up)
support_h = 55;       // back support height along the case
fit_gap = 0.5;        // clearance round the case in the cradle
stand_P = [22, 12];   // where the case's bottom front edge sits in the stand's side profile

/* ---------- monolith stand + nameplate ---------- */
mono_h = 32;          // block height
mono_d = 85;          // block depth
mono_lean = 15;       // the front face leans back this much from vertical
mono_side = 4;        // block wider than the case by this on each side
mono_c = 1.2;         // chamfer on every outer edge
slot_x = 22;          // case front face -> block front, measured on the top surface
slot_depth = 11;      // how far the case goes into the block (the window starts 13 mm up the case)
slot_gap = 0.3;       // clearance round the case in its slot (snug: the slot alone holds it)
pad_d = 10.5;         // pockets underneath for 10 mm self-adhesive felt or rubber feet
pad_depth = 1.0;

plate_w = 132;        // nameplate, inlaid in the front face
plate_h = 17;
plate_t = 2.4;
plate_gap = 0.2;      // shadow line round the nameplate (and a press fit)
inlay = 1.0;          // depth of the white inlay: 5 layers, enough for white to stay white over black
icon_h = 10;          // height of the [T] mark
name_size = 8;        // "TFT Panel": cap height ~= this
name = "TFT Panel";
name_font = "Noto Sans:style=SemiBold";
logo_gap = 4.5;

$fn = 48;

/* ---------- derived ---------- */
W = pcb_w + 2 * (gap + wall);
H = pcb_h + 2 * (gap + wall);
z_pcb_front = front_t + glass_to_pcb;
z_pcb_back = z_pcb_front + pcb_t;
z_walls = z_pcb_back + back_clear;          // height of the front shell
T = z_walls + back_t;                         // closed case thickness
ox = wall + gap;                              // PCB origin inside the case
oy = wall + gap;
holes = [for (i = [0, 1], j = [0, 1])
    [ox + (pcb_w - hole_dx) / 2 + i * hole_dx, oy + (pcb_h - hole_dy) / 2 + j * hole_dy]];
win = [ox + glass_x + aa_x - win_margin, oy + glass_y + aa_y - win_margin,
       aa_w + 2 * win_margin, aa_h + 2 * win_margin];

module rounded(w, h, r) {
    hull() for (x = [r, w - r], y = [r, h - r]) translate([x, y]) circle(r);
}

// Front shell in a "depth" frame: x, y as seen from the front, z = depth from the front face.
module front_raw(height = z_walls) {
    difference() {
        union() {
            difference() {
                linear_extrude(height) rounded(W, H, corner_r);
                translate([0, 0, front_t]) linear_extrude(height)
                    translate([wall, wall]) rounded(W - 2 * wall, H - 2 * wall, max(corner_r - wall, 0.5));
            }
            // pillars: from the bezel to the PCB front face, beside the glass
            for (p = holes) translate([p[0], p[1], 0]) cylinder(d = pillar_d, h = z_pcb_front);
        }
        // window, chamfered 45 deg towards the viewer so a finger reaches the edges
        hull() {
            translate([win[0], win[1], front_t - 0.01]) cube([win[2], win[3], 0.02]);
            translate([win[0] - front_t, win[1] - front_t, -0.01]) cube([win[2] + 2 * front_t, win[3] + 2 * front_t, 0.02]);
        }
        translate([win[0], win[1], -1]) cube([win[2], win[3], front_t + 2]);
        // glass pocket: the pillars must not touch the glass
        translate([ox + glass_x - 0.5, oy + glass_y - 0.5, front_t])
            cube([glass_w + 1, glass_h + 1, glass_to_pcb + 0.01]);
        // screw pilots
        for (p = holes) translate([p[0], p[1], 0.6]) cylinder(d = pilot_d, h = 50);
        // right side: UART USB-C
        translate([W - wall - 1, oy + usb_uart_y - usb_open_w / 2, z_pcb_back + usb_z - usb_open_h / 2])
            cube([wall + 2, usb_open_w, usb_open_h]);
        // right side: BOOT and RESET pin holes
        for (y = [reset_y, boot_y])
            translate([W - wall - 1, oy + y, z_pcb_back + button_z]) rotate([0, 90, 0]) cylinder(d = button_hole_d, h = wall + 2);
        // bottom wall: room for the glass FPC fold
        translate([ox + fpc_x0, wall - 1, z_pcb_front - 1]) cube([fpc_x1 - fpc_x0, 1.01, pcb_t + 3]);
    }
}

module back_cover() {   // device frame: outside face at z = 0, posts towards the front
    difference() {
        union() {
            linear_extrude(back_t) rounded(W, H, corner_r);
            // lip inside the walls
            translate([0, 0, back_t]) linear_extrude(lip_h) difference() {
                translate([wall + lip_gap, wall + lip_gap])
                    rounded(W - 2 * (wall + lip_gap), H - 2 * (wall + lip_gap), max(corner_r - wall, 0.5));
                translate([wall + lip_gap + 1.6, wall + lip_gap + 1.6])
                    rounded(W - 2 * (wall + lip_gap + 1.6), H - 2 * (wall + lip_gap + 1.6), 0.5);
            }
            // posts pressing the PCB round its holes
            for (p = holes) translate([p[0], p[1], 0]) cylinder(d = pillar_d, h = back_t + back_clear);
        }
        for (p = holes) translate([p[0], p[1], 0]) {
            translate([0, 0, -1]) cylinder(d = screw_d + 0.4, h = 50);
            translate([0, 0, -0.01]) cylinder(d1 = head_d + 0.4, d2 = screw_d + 0.4, h = (head_d - screw_d) / 2);  // 90 deg countersink
        }
        // vents in the upper half (the warm air rises out of them)
        for (i = [0 : 11]) translate([W / 2 - 66 + i * 12, H * 0.55, -1])
            linear_extrude(back_t + 2) hull() { circle(1.5); translate([0, H * 0.3]) circle(1.5); }
        // keep the lip clear of the USB-C plug and the buttons (right) and the FPC fold (bottom)
        translate([W - wall - 2.5, oy + usb_uart_y - usb_open_w / 2 - 1, back_t - 0.01])
            cube([3, usb_open_w + 2 + (boot_y - usb_uart_y) + 3, lip_h + 1]);
        translate([ox + fpc_x0, wall - 0.5, back_t - 0.01]) cube([fpc_x1 - fpc_x0, 3, lip_h + 1]);
    }
}

module stand() {
    a = tilt;
    P = stand_P;
    module case_local(x0, x1, y0, y1) translate(P) rotate(-a) translate([x0, y0]) square([x1 - x0, y1 - y0]);
    linear_extrude(stand_w) intersection() {
        difference() {
            hull() {
                square([stand_depth, stand_base_h]);
                case_local(-4, T + fit_gap + 6, -4, support_h);
            }
            case_local(-fit_gap, T + fit_gap, 0, 500);           // the slot
            case_local(-20, -fit_gap + 0.01, lip_front_h, 500);  // keep the front lip low
        }
        translate([-50, 0]) square([300, 300]);                  // flat on the desk
    }
}

module front_print(height = z_walls) translate([W, 0, 0]) mirror([1, 0, 0]) front_raw(height);  // screen face down
module front_device() translate([0, 0, T]) mirror([0, 0, 1]) front_raw();

module closed_case() {   // device frame
    color("SteelBlue") front_device();
    color("LightSteelBlue") back_cover();
    // the board, for reference
    %translate([ox, oy, T - z_pcb_back]) cube([pcb_w, pcb_h, pcb_t]);
    %translate([ox + glass_x, oy + glass_y, T - front_t - (glass_to_pcb - 0.4)]) cube([glass_w, glass_h, glass_to_pcb - 0.4]);
}

/* ---------- monolith stand ---------- */
mono_w = W + 2 * mono_side;
mono_u = [sin(tilt), cos(tilt)];                                 // up the case, in the side profile
mono_Q = [slot_x, mono_h] - slot_depth * mono_u;                  // case bottom front edge
mono_face_len = mono_h / cos(mono_lean);

module mono_profile() {
    offset(delta = mono_c, chamfer = true) offset(delta = -mono_c)
        polygon([[0, 0], [mono_d, 0], [mono_d, mono_h], [mono_h * tan(mono_lean), mono_h]]);
}

// face frame: x up the front face, y out of it, z across the width
module on_front_face() rotate([0, 0, 90 - mono_lean]) children();

module monolith() {   // side profile in x-y (x = depth from the front, y up), width along z
    difference() {
        hull() {
            translate([0, 0, mono_c]) linear_extrude(mono_w - 2 * mono_c) mono_profile();
            linear_extrude(mono_w) offset(delta = -mono_c) mono_profile();
        }
        // the slot the case stands in, leaning back by tilt
        translate([mono_Q[0], mono_Q[1], mono_side - slot_gap]) rotate([0, 0, -tilt])
            translate([-slot_gap, 0, 0]) cube([T + 2 * slot_gap, 100, W + 2 * slot_gap]);
        // nameplate recess
        on_front_face() translate([(mono_face_len - plate_h) / 2 - plate_gap, -plate_t, (mono_w - plate_w) / 2 - plate_gap])
            cube([plate_h + 2 * plate_gap, plate_t + 1, plate_w + 2 * plate_gap]);
        // felt-pad pockets underneath
        for (x = [14, mono_d - 14], z = [16, mono_w - 16])
            translate([x, -0.01, z]) rotate([-90, 0, 0]) cylinder(d = pad_d, h = pad_depth + 0.01);
    }
}

/* ---------- nameplate: seen from the front, face at z = plate_t ---------- */
icon_s = icon_h / 50;   // the mark's drawing is 96 units, its strokes span x 19..77, y 23..73
name_tm = textmetrics(name, size = name_size, font = name_font);
logo_x0 = (plate_w - (58 * icon_s + logo_gap + name_tm.size[0])) / 2;

module icon_rect(x, y, w, h) {   // a rectangle in the drawing's units (y down), mapped onto the plate
    translate([logo_x0 + (x - 19) * icon_s, (plate_h - icon_h) / 2 + (73 - y - h) * icon_s]) square([w * icon_s, h * icon_s]);
}
module icon_bars() {
    for (b = [[36, 58, 3, 6], [42, 54, 3, 14], [48, 50, 3, 22], [54, 56, 3, 10], [60, 60, 3, 3]])
        icon_rect(b[0], b[1], b[2], b[3]);
}
module icon_white() {
    difference() {
        union() {
            icon_rect(19, 23, 6, 50); icon_rect(19, 67, 14, 6);                            // [
            icon_rect(71, 23, 6, 50); icon_rect(63, 67, 14, 6); icon_rect(63, 23, 14, 6);  // ]
            icon_rect(36, 34, 24, 6); icon_rect(45, 34, 6, 16);   // T (its stem stops where the tall bar starts)
        }
        icon_bars();
    }
}
module name_2d() {
    translate([logo_x0 + 58 * icon_s + logo_gap - name_tm.position[0], (plate_h - name_size) / 2])
        text(name, size = name_size, font = name_font);
}
module inlay_3d() translate([0, 0, plate_t - inlay]) linear_extrude(inlay + 0.01) children();

module plate_base() {
    difference() {
        hull() {   // 0.4 mm chamfer round the face, which also stops the first layer flaring
            cube([plate_w, plate_h, plate_t - 0.4]);
            translate([0.4, 0.4, 0]) cube([plate_w - 0.8, plate_h - 0.8, plate_t]);
        }
        inlay_3d() { icon_white(); icon_bars(); name_2d(); }
    }
}
module plate_white() inlay_3d() { icon_white(); name_2d(); }
module plate_accent() inlay_3d() icon_bars();
module plate_white_all() inlay_3d() { icon_white(); icon_bars(); name_2d(); }   // white + bars: a two-colour print
module plate_print() translate([plate_w, 0, plate_t]) rotate([0, 180, 0]) children();   // face down

module monolith_assembly() {
    color([0.12, 0.12, 0.13]) monolith();
    on_front_face() multmatrix([[0, 1, 0, (mono_face_len - plate_h) / 2], [0, 0, 1, -plate_t], [1, 0, 0, (mono_w - plate_w) / 2], [0, 0, 0, 1]]) {
        color([0.1, 0.1, 0.11]) plate_base();
        color([0.96, 0.95, 0.93]) plate_white();
        color([0.43, 0.71, 0.43]) plate_accent();
    }
    translate([mono_Q[0], mono_Q[1], mono_side]) rotate([0, 0, -tilt])
        multmatrix([[0, 0, -1, T], [0, 1, 0, 0], [1, 0, 0, 0], [0, 0, 0, 1]]) closed_case();
}

if (part == "front") front_print();
else if (part == "back") back_cover();
else if (part == "stand") stand();
else if (part == "fit") front_print(z_pcb_front + 2);
else if (part == "monolith") translate([0, mono_w, 0]) rotate([90, 0, 0]) monolith();   // flat on its base
else if (part == "plate_base") plate_print() plate_base();
else if (part == "plate_white") plate_print() plate_white();
else if (part == "plate_accent") plate_print() plate_accent();
else if (part == "plate_white_all") plate_print() plate_white_all();
else if (part == "monolith_view") rotate([90, 0, 0]) monolith_assembly();
else {
    closed_case();
    // beside it, the closed case standing in the stand (stand profile in x-z, extruded along -y)
    translate([0, -150, 0]) rotate([90, 0, 0]) {
        color("Gray") stand();
        translate([stand_P[0], stand_P[1], -(W - stand_w) / 2]) rotate(-tilt)
            // device (x, y, z) -> profile (T - z, y, x): the front face against the stand's front lip
            multmatrix([[0, 0, -1, T], [0, 1, 0, 0], [1, 0, 0, 0], [0, 0, 0, 1]]) closed_case();
    }
}
