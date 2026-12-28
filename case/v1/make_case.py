"""
make_case.py - parametric enclosure for a P3 64x32 HUB75 LED matrix clock.

Builds two STLs (millimetres, the unit slicers expect):
  matrix_clock_case.stl      - one-piece tray. Panel drops in from the front
                               and is screwed from behind through 4 standoffs.
  hole_check_template.stl    - 1.6 mm skeleton plate with the same 4 holes.
                               Print it first (~20 min), lay it on the back of
                               the panel, confirm the holes line up.

Edit the PARAMETERS block, then:
    pip install manifold3d trimesh numpy
    python make_case.py

Inch equivalents are printed at the end.
"""
import numpy as np
import trimesh
from manifold3d import Manifold, CrossSection, JoinType

# ======================= PARAMETERS (mm) =======================
PANEL_W, PANEL_H = 192.9, 96.87  # Waveshare P3: 96.87 measured; length sized up from tape 7-9/16 in
PANEL_T   = 14.61   # measured LED face to back rim
FIT       = 0.6     # clearance per side around the panel (easy drop-in)
WALL      = 3.0     # side wall thickness
FLOOR     = 3.0     # back wall thickness
CAVITY    = 34.0    # space behind the panel: 1.03 in adapter stack + 0.08 in pads + ~0.23 in clearance
FACE_PROUD = 1.0    # walls stand this far in front of the LEDs (edge guard)
CORNER_R  = 4.0     # outer corner radius (front view)

# Panel mounting holes (the threaded holes the magnet feet screw into),
# measured from the panel CENTRE, x along the long side. MEASURE YOURS.
PANEL_HOLES = [(-87.465, -29.345), (87.465, -29.345), (-87.465, 29.345), (87.465, 29.345)]  # 174.93 mm (template-verified) x 58.69 mm (calipers)
SLOT_HALF = 1.5     # holes slotted +/-1.5 mm along X to absorb tape-measure error

BOSS_D    = 10.0    # standoff outer diameter
SCREW_D   = 3.8     # M3 clearance, opened up after template fit (was 3.4)
HEAD_D    = 6.8     # M3 socket head clearance (counterbore from the back)
BOSS_CAP  = 3.0     # solid material under the panel the screw clamps through
                    # -> use M3 x 8 mm socket-head screws (5 mm of thread engagement)

ADAPTER_W, ADAPTER_H = 71.0, 59.95  # measured board outline (long side along X)
ADAPTER_CENTER = (-22.0, 0.0)       # connector edge faces +X, toward the power hole
ADAPTER_HOLES_DX, ADAPTER_HOLES_DY = 62.0, 51.95  # measured standoff centres
PAD_D, PAD_H = 8.0, 2.0             # raised pads the brass standoffs sit on
AD_SCREW_D = 3.2                    # clears M2.5 or M3
AD_HEAD_D, AD_HEAD_DEPTH = 6.2, 2.0 # counterbore from outside so heads sit flush

POWER_HOLE_D = 11.0                 # passes a 5.5 mm barrel plug + strain relief
POWER_HOLE_X = 58.0                 # through the BOTTOM wall (-Y) so the cord hangs straight down
POWER_HOLE_Z = 20.0                 # hole centre height above the print bed (~ DC jack height)
TIE_POS = (58.0, -36.0)             # internal zip-tie bridge just inside the hole
VENT_W, VENT_L, VENT_N, VENT_PITCH = 2.5, 12.0, 12, 8.0
VENT_Y = (38.0, -40.0)              # one row near top, one near bottom
KEYHOLES = [(-70.0, 20.0), (70.0, 20.0)]   # wall-hang; fits #6 or #8 pan/round-head screws
KEY_ENTRY_D, KEY_SLOT_W, KEY_SLOT_L = 9.5, 4.5, 10.0
KEY_PAD_D, KEY_PAD_H = 24.0, 3.0    # thickens the back to 0.24 in around each keyhole  # wall-hang keyholes (#6 / M3.5 screw)
# ===============================================================

OUT_W = PANEL_W + 2 * (FIT + WALL)
OUT_H = PANEL_H + 2 * (FIT + WALL)
OUT_D = FLOOR + CAVITY + PANEL_T + FACE_PROUD
PANEL_BACK_Z = FLOOR + CAVITY       # standoff tops / panel back plane


def box(w, h, d, x=0.0, y=0.0, z=0.0):
    """Axis-aligned box centred on x,y in XY, base at z."""
    return Manifold.cube([w, h, d], center=False).translate([x - w / 2, y - h / 2, z])


def cyl(dia, h, x=0.0, y=0.0, z=0.0, seg=64):
    return Manifold.cylinder(h, dia / 2, dia / 2, seg).translate([x, y, z])


def slot(dia, h, x, y, z, half=None):
    """Round hole stretched +/-half along X (hull of two cylinders)."""
    half = SLOT_HALF if half is None else half
    return Manifold.hull(cyl(dia, h, x - half, y, z) + cyl(dia, h, x + half, y, z))


def rounded_rect(w, h, r, d):
    cs = CrossSection.square([w - 2 * r, h - 2 * r], center=True).offset(
        r, JoinType.Round, quality=48)
    return Manifold.extrude(cs, d)


def build_case():
    shell = rounded_rect(OUT_W, OUT_H, CORNER_R, OUT_D)
    inner_w, inner_h = PANEL_W + 2 * FIT, PANEL_H + 2 * FIT
    shell -= box(inner_w, inner_h, OUT_D, z=FLOOR)

    # standoffs
    for (x, y) in PANEL_HOLES:
        shell += slot(BOSS_D, PANEL_BACK_Z, x, y, 0)

    # adapter: 4 raised pads; the supplied brass standoffs screw onto them from behind
    ax, ay = ADAPTER_CENTER
    ad_holes = [(ax + sx * ADAPTER_HOLES_DX / 2, ay + sy * ADAPTER_HOLES_DY / 2)
                for sx in (-1, 1) for sy in (-1, 1)]
    for (x, y) in ad_holes:
        shell += cyl(PAD_D, FLOOR + PAD_H, x, y)

    # keyhole reinforcement pads (inside), and a zip-tie bridge for the power cord
    for (kx, ky) in KEYHOLES:
        shell += Manifold.hull(cyl(KEY_PAD_D, FLOOR + KEY_PAD_H, kx, ky)
                               + cyl(KEY_PAD_D, FLOOR + KEY_PAD_H, kx, ky + KEY_SLOT_L))
    tx, ty = TIE_POS
    shell += box(12.0, 6.0, FLOOR + 7.0, tx, ty) - box(13.0, 4.0, 3.0, tx, ty, FLOOR)  # 0.16 x 0.12 in tunnel

    cut = None

    def add(m):
        nonlocal cut
        cut = m if cut is None else cut + m

    # standoff bores: screw clearance full height, head counterbore from the back
    for (x, y) in PANEL_HOLES:
        add(slot(SCREW_D, PANEL_BACK_Z + 1, x, y, -0.5))
        add(slot(HEAD_D, PANEL_BACK_Z - BOSS_CAP + 0.5, x, y, -0.5))

    for (x, y) in ad_holes:
        add(cyl(AD_SCREW_D, FLOOR + PAD_H + 1, x, y, -0.5))
        add(cyl(AD_HEAD_D, AD_HEAD_DEPTH + 0.5, x, y, -0.5))

    # power entry through the bottom wall, teardrop-topped so it prints without support
    r = POWER_HOLE_D / 2
    wall_y = -(OUT_H / 2)
    tear = Manifold.hull(
        Manifold.cylinder(WALL + FIT + 2, r, r, 48).rotate([-90, 0, 0])
        + box(0.6, WALL + FIT + 2, 0.6, 0, (WALL + FIT + 2) / 2, r * 1.414 - 0.3)
    ).translate([POWER_HOLE_X, wall_y - 1, POWER_HOLE_Z])
    add(tear)

    # vents
    for vy in VENT_Y:
        span = (VENT_N - 1) * VENT_PITCH
        for i in range(VENT_N):
            add(box(VENT_W, VENT_L, FLOOR + 1, -span / 2 + i * VENT_PITCH, vy, -0.5))

    # keyholes: entry hole, slot running UP (+Y) so the case drops down onto the screws
    for (kx, ky) in KEYHOLES:
        add(cyl(KEY_ENTRY_D, FLOOR + KEY_PAD_H + 1, kx, ky, -0.5))
        add(box(KEY_SLOT_W, KEY_SLOT_L, FLOOR + KEY_PAD_H + 1, kx, ky + KEY_SLOT_L / 2, -0.5))
        add(cyl(KEY_SLOT_W, FLOOR + KEY_PAD_H + 1, kx, ky + KEY_SLOT_L, -0.5))
        # head pocket behind the slot so the screw head slides freely inside
        add(Manifold.hull(cyl(KEY_ENTRY_D, KEY_PAD_H + 0.5, kx, ky, FLOOR)
                          + cyl(KEY_ENTRY_D, KEY_PAD_H + 0.5, kx, ky + KEY_SLOT_L, FLOOR)))

    return shell - cut


def build_template():
    t = 1.6
    plate = box(PANEL_W, PANEL_H, t) - box(PANEL_W - 10, PANEL_H - 10, t + 1, z=-0.5)
    for (x, y) in PANEL_HOLES:
        plate += cyl(BOSS_D, t, x, y)
    # cross braces corner-to-corner through the hole rings
    xs = sorted({p[0] for p in PANEL_HOLES}); ys = sorted({p[1] for p in PANEL_HOLES})
    for y in ys:
        plate += box(PANEL_W - 4, 4, t, 0, y)
    for x in xs:
        plate += box(4, PANEL_H - 4, t, x, 0)
    for (x, y) in PANEL_HOLES:
        plate -= slot(SCREW_D, t + 1, x, y, -0.5)
    return plate


def save(m, path):
    mesh = m.to_mesh()
    tm = trimesh.Trimesh(vertices=np.asarray(mesh.vert_properties)[:, :3],
                         faces=np.asarray(mesh.tri_verts), process=True)
    assert tm.is_watertight, path
    tm.export(path)
    return tm


if __name__ == "__main__":
    case = save(build_case(), "matrix_clock_case.stl")
    tmpl = save(build_template(), "hole_check_template.stl")
    mm2in = 1 / 25.4
    print(f"Case outside: {OUT_W*mm2in:.2f} x {OUT_H*mm2in:.2f} x {OUT_D*mm2in:.2f} in "
          f"({OUT_W:.1f} x {OUT_H:.1f} x {OUT_D:.1f} mm)")
    print(f"Panel pocket: {(PANEL_W+2*FIT)*mm2in:.3f} x {(PANEL_H+2*FIT)*mm2in:.3f} in, "
          f"standoff tops {PANEL_BACK_Z*mm2in:.3f} in above the print bed")
    print("Holes from panel centre (in):",
          ", ".join(f"({x*mm2in:+.3f}, {y*mm2in:+.3f})" for x, y in PANEL_HOLES))
    print(f"Case volume {case.volume/1000:.0f} cm^3, template {tmpl.volume/1000:.1f} cm^3")
