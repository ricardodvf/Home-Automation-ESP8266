// Base station case: front shell holding the 3.2" TFT, back lid carrying the ESP protoboard.
// Units: mm. Values marked MEASURE are typical sizes, not measured on the real parts: check them before printing.
//
// Export (from the repo root):
//   openscad -D 'part="front"' -o case/front.stl case/base_station_case.scad
//   openscad -D 'part="back"'  -o case/back.stl  case/base_station_case.scad
// Print the front face-down and the lid flat side down; no supports needed. Screws: 4x M3x8 (display),
// 4x M3x6 (protoboard), 4x M3x10 countersunk (lid), all self-tapping into the printed posts.

part = "assembly"; // "front", "back", "assembly" (exploded preview)

/* ---------- Display module (red "3.2 TFT SPI 240x320 V1.0", pin header J2 on the right) ---------- */
disp_pcb         = [89.5, 55.0];  // MEASURE: PCB width x height
disp_pcb_t       = 1.67;          // measured (calipers)
disp_glass_t     = 4.0;           // PCB front surface to the front of the glass: measured 3.94 (5.61 total - 1.67 PCB)
disp_glass       = [77.5, 55.0];  // MEASURE: glass outline (only used for the preview model)
disp_glass_off   = [0, 0];        // glass centre relative to PCB centre (+x = header side), from photos
view             = [66.0, 50.0];  // window in the front: lit area (~64.5 x 49.5) plus ~1 mm
view_off         = [-2.5, 0];     // window centre relative to PCB centre: the lit area sits ~2.5 mm away from the header
disp_hole_pitch  = [83.45, 49.45];// hole centre to hole centre, measured (calipers)
disp_hole_inset  = (disp_pcb - disp_hole_pitch) / 2;   // holes assumed centred on the PCB
disp_rear_clear  = 17;            // behind the display PCB: header pins + dupont plugs + SD slot

/* ---------- ESP protoboard (NodeMCU + nRF24L01), mounted on the lid, parts facing the display ---------- */
board            = [89.0, 52.5];  // MEASURE: protoboard size, same orientation as the display
board_off        = [0, 0];        // board centre relative to the case centre
board_t          = 1.6;
board_comp_h     = 24;            // MEASURE: tallest part above the protoboard (NodeMCU on headers, nRF24, capacitor)
board_standoff   = 4;             // gap under the protoboard for solder joints
board_holes      = true;          // false if the protoboard has no mounting holes (glue/tape it instead)
board_hole_inset = [3.5, 3.5];    // MEASURE

/* ---------- NodeMCU micro-USB opening ---------- */
usb_side         = "left";        // wall the USB socket faces, seen from the front: left, right, top, bottom
usb_offset       = 0;             // along that wall, from its centre (+ = right/up)
usb_above_board  = 9;             // MEASURE: USB socket centre above the protoboard surface
usb_hole         = [12, 8];       // opening for the plug overmold

/* ---------- Case ---------- */
wall        = 2.2;
front_t     = 2.0;
back_t      = 2.4;
clear       = 0.8;   // gap around the PCBs
corner_r    = 6;
post_r      = 3.5;   // lid screw posts in the corners
post_inset  = 3;     // post centre from the inner walls
pilot_d     = 2.5;   // for M3 self-tapping screws
screw_d     = 3.4;
wall_mount  = true;  // two keyhole slots in the lid
$fn = 48;

/* ---------- derived ---------- */
// The posts sit in the corners, so the cavity grows until the PCB corners clear them.
post_margin = post_inset + (post_r + 0.4) / sqrt(2);
inner = [max(disp_pcb.x, board.x + 2 * abs(board_off.x)) + 2 * (clear + post_margin),
         max(disp_pcb.y, board.y + 2 * abs(board_off.y)) + 2 * (clear + post_margin)];
outer = inner + [2 * wall, 2 * wall];
depth = front_t + disp_glass_t + disp_pcb_t + disp_rear_clear + board_comp_h + board_t + board_standoff;
face_in   = depth - front_t;                       // inner side of the front face
disp_back = face_in - disp_glass_t - disp_pcb_t;    // back of the display PCB
board_z   = board_standoff;                         // underside of the protoboard (lid inner face = z 0)
posts = [for (sx = [-1, 1], sy = [-1, 1]) [sx * (inner.x / 2 - post_inset), sy * (inner.y / 2 - post_inset)]];

echo(str("Case outside: ", outer.x + 0, " x ", outer.y + 0, " x ", depth + back_t, " mm"));

module rrect(size, r) { offset(r) square([size.x - 2 * r, size.y - 2 * r], center = true); }
module rbox(size, h, r) { linear_extrude(h) rrect(size, r); }

module corner_holes(size, inset) {
  for (sx = [-1, 1], sy = [-1, 1]) translate([sx * (size.x / 2 - inset.x), sy * (size.y / 2 - inset.y)]) children();
}

module usb_cut() {
  zc = board_z + board_t + usb_above_board;
  horizontal = usb_side == "left" || usb_side == "right";
  pos = usb_side == "left"  ? [-outer.x / 2, usb_offset] :
        usb_side == "right" ? [ outer.x / 2, usb_offset] :
        usb_side == "top"   ? [usb_offset,  outer.y / 2] : [usb_offset, -outer.y / 2];
  translate([pos.x, pos.y, zc])
    cube(horizontal ? [wall * 4, usb_hole.x, usb_hole.y] : [usb_hole.x, wall * 4, usb_hole.y], center = true);
}

// Front shell: open at z = 0 (lid side), front face at z = depth.
module front() {
  difference() {
    union() {
      difference() {
        rbox(outer, depth, corner_r);
        translate([0, 0, -1]) rbox(inner, face_in + 1, corner_r - wall);
      }
      // Display standoffs: the glass rests on the front face, screws come from behind through the PCB.
      // Trimmed where they would touch the glass (0.3 mm clearance), so the glass sits flat on the face.
      difference() {
        corner_holes(disp_pcb, disp_hole_inset)
          translate([0, 0, face_in - disp_glass_t]) cylinder(r = 3, h = disp_glass_t + 0.01);
        translate([disp_glass_off.x, disp_glass_off.y, face_in - disp_glass_t - 1])
          linear_extrude(disp_glass_t + 2) square(disp_glass + [0.6, 0.6], center = true);
      }
      // Lid posts, ending behind the display with a 45° support into the walls (printable face-down).
      for (p = posts) {
        top = disp_back - 1;
        translate([p.x, p.y, 0]) cylinder(r = post_r, h = top);
        hull() {
          translate([p.x, p.y, top - 0.01]) cylinder(r = post_r, h = 0.01);
          translate([sign(p.x) * (inner.x / 2 - 0.5), sign(p.y) * (inner.y / 2 - 0.5), top + 2 * post_r])
            cube([1, 1, 0.01], center = true);
        }
        hull() {  // tie the post into the corner walls
          translate([p.x, p.y, 0]) cylinder(r = post_r, h = top);
          translate([sign(p.x) * (inner.x / 2 - 0.5), sign(p.y) * (inner.y / 2 - 0.5), top / 2]) cube([1, 1, top], center = true);
        }
      }
    }
    // Window with a 45° bevel towards the front.
    translate([view_off.x, view_off.y, face_in - 0.01])
      hull() {
        linear_extrude(0.01) square(view, center = true);
        translate([0, 0, front_t + 0.02]) linear_extrude(0.01) square(view + [2 * front_t, 2 * front_t], center = true);
      }
    corner_holes(disp_pcb, disp_hole_inset) translate([0, 0, face_in - disp_glass_t - 1]) cylinder(d = pilot_d, h = disp_glass_t);
    for (p = posts) translate([p.x, p.y, -1]) cylinder(d = pilot_d, h = disp_back - 2);
    usb_cut();
  }
}

// Lid: flat plate at z = -back_t..0 with a locating lip and the protoboard standoffs.
module back() {
  lip_h = 2.5;
  difference() {
    union() {
      translate([0, 0, -back_t]) rbox(outer, back_t, corner_r);
      difference() {  // lip, cut away around the posts
        rbox(inner - [0.6, 0.6], lip_h, corner_r - wall);
        translate([0, 0, -1]) rbox(inner - [3.6, 3.6], lip_h + 2, max(corner_r - wall - 1.5, 0.5));
        for (p = posts) translate([p.x, p.y, -1]) cylinder(r = post_r + 0.5, h = lip_h + 2);
        for (p = posts) translate([sign(p.x) * inner.x / 2, sign(p.y) * inner.y / 2, -1])
          cube([2 * (post_inset + post_r + 0.5), 2 * (post_inset + post_r + 0.5), 2 * lip_h + 4], center = true);
      }
      if (board_holes) translate([board_off.x, board_off.y, 0])
        corner_holes(board, board_hole_inset) cylinder(r = 3, h = board_standoff);
    }
    for (p = posts) translate([p.x, p.y, -back_t - 1]) {
      cylinder(d = screw_d, h = back_t + 2);
      cylinder(d1 = 6.4, d2 = screw_d, h = 1 + (6.4 - screw_d) / 2);  // countersink
    }
    if (board_holes) translate([board_off.x, board_off.y, 0])
      corner_holes(board, board_hole_inset) translate([0, 0, -back_t + 0.8]) cylinder(d = pilot_d, h = board_standoff + back_t);
    // Vents
    for (i = [-2 : 2]) translate([i * 9, 0, -back_t - 1]) linear_extrude(back_t + 2) rrect([3, inner.y * 0.35], 1.4);
    // Keyholes for a wall screw (head up to 8 mm), the case hangs down onto the screw.
    if (wall_mount) for (sx = [-1, 1]) translate([sx * inner.x * 0.22, inner.y * 0.26, -back_t - 1]) {
      cylinder(d = 8.5, h = back_t + 2);
      translate([0, 5, 0]) cylinder(d = 4.2, h = back_t + 2);
      translate([-2.1, 0, 0]) cube([4.2, 5, back_t + 2]);
    }
  }
}

// Simple stand-ins for the electronics, for the preview only.
module display_model() {
  color("firebrick") translate([0, 0, disp_back]) linear_extrude(disp_pcb_t) difference() {
    square(disp_pcb, center = true);
    corner_holes(disp_pcb, disp_hole_inset) circle(d = 3);
  }
  color("black") translate([disp_glass_off.x, disp_glass_off.y, disp_back + disp_pcb_t]) linear_extrude(disp_glass_t - 0.5) square(disp_glass, center = true);
  color("royalblue") translate([view_off.x, view_off.y, face_in - 0.5]) linear_extrude(0.4) square(view - [1, 1], center = true);
}
module board_model() {
  translate([board_off.x, board_off.y, board_z]) {
    color("darkgreen") linear_extrude(board_t) square(board, center = true);
    color("dimgray") translate([0, 0, board_t]) linear_extrude(board_comp_h) square([board.x * 0.4, board.y * 0.6], center = true);
  }
}

if (part == "front") rotate([180, 0, 0]) translate([0, 0, -depth]) front();   // face down on the bed
else if (part == "back") translate([0, 0, back_t]) back();
else {
  explode = 30;
  %front();
  display_model();
  translate([0, 0, -explode]) { back(); board_model(); }
}
