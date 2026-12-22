"""Fuse cradle: a dummy 18650 that carries the pack's inline fuse holder.

    pip install manifold3d
    python3 cad/insert/fuse_cradle.py
        -> cad/insert/out/fuse_cradle.stl  (and a .svg showing how it sits)

The insert's battery tube is 41.5 x 42.5 mm inside. Two 2-cell holders back to
back, with cells in, fill it: the cells stand proud of the holders' open faces.
An inline fuse holder does not fit beside them. This part takes the place of
the fourth cell: it drops into one bay of a holder, the fuse holder snaps into
it, and the pack (three cells, fuse and leads) still slides out through the
door as one block.

The fuse's leads leave the cradle at its two ends, into the valley beside the
neighbouring cell, and cross the holder's end wall between the contact tabs.

It prints flat side down, channel up: no supports.

All dimensions in mm. z runs along the cell, y points out of the holder's open
face, x is across the bay. The cell's axis is x = y = 0.
"""
from pathlib import Path
import math
import struct

import manifold3d as m3

HERE = Path(__file__).parent

# --- Measured ---------------------------------------------------------------------
FUSE_DIA = 10.25          # R3-32 inline holder, fattest part
FUSE_LEN = 45.8           # closed body
PACK = (32.5, 40.1, 77.6) # two holders back to back, empty: stack, width, length
TUBE = (42.5, 41.5)       # insert rev07 battery tube inside

# --- Standard 18650 ----------------------------------------------------------------
CELL_DIA = 18.4
CELL_LEN = 65.0
CELL_PITCH = 20.0         # ASSUMED: bay centre to bay centre (the holder is 40.1 wide)

# --- Part ----------------------------------------------------------------------------
BODY_DIA = 18.0           # a little under a cell, so it drops in easily
BODY_LEN = CELL_LEN       # the holder's springs grip it like a cell
FLAT_DROP = 1.4           # flat on the underside, to print on
CH_CLEAR = 0.5            # channel diameter over the fuse body
CH_END_CLEAR = 1.0        # channel length over the fuse body
CH_Y = 2.3                # channel axis above the cell axis
SNAP = 0.35               # the channel mouth is this much narrower than the fuse body
WIRE_DROP = 2.0           # lead pocket floor, below the channel axis (leads up to 4 mm)

R = BODY_DIA / 2
CH_R = (FUSE_DIA + CH_CLEAR) / 2
CH_LEN = FUSE_LEN + CH_END_CLEAR
END = (BODY_LEN - CH_LEN) / 2             # lead pocket at each end
MOUTH = FUSE_DIA - SNAP
LIP_Y = CH_Y + math.sqrt(CH_R ** 2 - (MOUTH / 2) ** 2)
FLAT_Y = -(R - FLAT_DROP)
WIRE_FLOOR = CH_Y - WIRE_DROP
N = 96
assert CH_Y + FUSE_DIA / 2 <= CELL_DIA / 2, "the fuse would stand proud of the cells"
assert CH_Y - CH_R - FLAT_Y >= 2.0, "floor under the fuse is too thin"


def box(x0, x1, y0, y1, z0, z1):
    return m3.Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate((x0, y0, z0))


def build():
    # Round like a cell, with a flat underneath and 45 degree flanks up to it.
    f = R + FLAT_Y                                         # half-width of the flat
    trough = m3.CrossSection([[(-f, FLAT_Y), (f, FLAT_Y), (f + 40, FLAT_Y + 40), (-f - 40, FLAT_Y + 40)]])
    body = (m3.CrossSection.circle(R, N) ^ trough).extrude(BODY_LEN)
    # Channel for the fuse body: round up to the lips, then straight out of the top.
    channel = (m3.Manifold.cylinder(CH_LEN, CH_R, CH_R, N).translate((0, CH_Y, END))
               + box(-MOUTH / 2, MOUTH / 2, LIP_Y - 0.01, R + 1, END, END + CH_LEN))
    # Lead pockets: everything above the pocket floor at both ends.
    pockets = (box(-R - 1, R + 1, WIRE_FLOOR, R + 1, -1, END)
               + box(-R - 1, R + 1, WIRE_FLOOR, R + 1, BODY_LEN - END, BODY_LEN + 1))
    return body - channel - pockets


def fuse():
    return m3.Manifold.cylinder(FUSE_LEN, FUSE_DIA / 2, FUSE_DIA / 2, N).translate(
        (0, CH_Y, (BODY_LEN - FUSE_LEN) / 2))


def for_printing(part):
    """Lying on its flat: the part's y becomes up."""
    return part.rotate((90.0, 0.0, 0.0)).translate((0.0, BODY_LEN, -FLAT_Y))


def write_stl(part, path):
    mesh = part.to_mesh()
    verts, tris = mesh.vert_properties, mesh.tri_verts
    with open(path, "wb") as fh:
        fh.write(b"Redlight fuse cradle".ljust(80, b" "))
        fh.write(struct.pack("<I", len(tris)))
        for t in tris:
            a, b, c = (verts[i][:3] for i in t)
            u, v = b - a, c - a
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            k = sum(x * x for x in n) ** 0.5 or 1.0
            fh.write(struct.pack("<12fH", *[x / k for x in n], *a, *b, *c, 0))
    return len(tris)


def write_svg(part, path):
    ink, grey, red, tan, steel = "#1c2321", "#5f6b66", "#c2185b", "#f2a23c", "#b9c2c9"
    o = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1320 760" width="1320" height="760" '
         'font-family="Inter, \'DejaVu Sans\', Arial, sans-serif">',
         '<rect width="1320" height="760" fill="#ffffff"/>',
         f'<text x="24" y="40" font-size="26" font-weight="700" fill="{ink}">Fuse cradle</text>',
         f'<text x="24" y="66" font-size="15" fill="{grey}">A dummy cell for the fourth bay. '
         'The fuse holder snaps into it and the pack stays one block.</text>']

    def text(x, y, msg, size=13, fill=ink, weight=400, anchor="middle"):
        return (f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
                f'text-anchor="{anchor}">{msg}</text>')

    # --- Left: section across the pack, in the tube --------------------------------------
    s = 9.0
    ox, oy = 250.0, 360.0
    stack, width, _ = PACK
    base = stack / 2                                       # holder floor to the stack's mid-plane
    cy = (TUBE[0] / 2 - 1.0) - CELL_DIA / 2                # ASSUMED: cell crowns 1 mm under the tube wall
    o.append(text(ox, 100, "Across the pack, inside the battery tube", 15, ink, 700))
    o.append(f'<rect x="{ox - TUBE[1] / 2 * s - 14:.1f}" y="{oy - TUBE[0] / 2 * s - 14:.1f}" '
             f'width="{TUBE[1] * s + 28:.1f}" height="{TUBE[0] * s + 28:.1f}" fill="{steel}" stroke="{ink}" stroke-width="1.4"/>')
    o.append(f'<rect x="{ox - TUBE[1] / 2 * s:.1f}" y="{oy - TUBE[0] / 2 * s:.1f}" width="{TUBE[1] * s:.1f}" '
             f'height="{TUBE[0] * s:.1f}" fill="#ffffff" stroke="{ink}" stroke-width="1.4"/>')
    o.append(f'<rect x="{ox - width / 2 * s:.1f}" y="{oy - base * s:.1f}" width="{width * s:.1f}" '
             f'height="{stack * s:.1f}" fill="#3a4046" fill-opacity="0.25" stroke="{ink}" stroke-width="1.2" '
             f'stroke-dasharray="5 4"/>')
    for sx in (-1, 1):
        for sy in (-1, 1):
            px, py = ox + sx * CELL_PITCH / 2 * s, oy - sy * cy * s
            if (sx, sy) == (1, 1):
                for poly in part.slice(BODY_LEN / 2).to_polygons():
                    d = " ".join(f"{px + x * s:.1f},{py - y * s:.1f}" for x, y in poly)
                    o.append(f'<polygon points="{d}" fill="{tan}" stroke="{ink}" stroke-width="1.4"/>')
                o.append(f'<circle cx="{px:.1f}" cy="{py - CH_Y * s:.1f}" r="{FUSE_DIA / 2 * s:.1f}" fill="#30343a" '
                         f'stroke="{ink}" stroke-width="1.2"/>')
                o.append(text(px, py - CH_Y * s + 4, "fuse", 12, "#ffffff", 700))
            else:
                o.append(f'<circle cx="{px:.1f}" cy="{py:.1f}" r="{CELL_DIA / 2 * s:.1f}" fill="#7fb3d5" '
                         f'stroke="{ink}" stroke-width="1.4"/>')
                o.append(text(px, py + 4, "cell", 12, ink, 700))
    vy = oy - (cy + CELL_DIA / 2 - 2.6) * s                # lead in the valley between the bays
    o.append(f'<circle cx="{ox:.1f}" cy="{vy:.1f}" r="{1.7 * s:.1f}" fill="#d64545" stroke="{ink}" stroke-width="1.2"/>')
    o.append(f'<line x1="{ox + 6:.1f}" y1="{vy - 20:.1f}" x2="{ox + 150:.1f}" y2="{oy - TUBE[0] / 2 * s - 34:.1f}" '
             f'stroke="{red}" stroke-width="1.4"/>')
    o.append(text(ox + 154, oy - TUBE[0] / 2 * s - 30, "lead, in the valley", 13, red, 700, "start"))
    o.append(text(ox, oy + 4, "holders, back to back (dashed)", 12, ink, 700))
    o.append(text(ox, oy + TUBE[0] / 2 * s + 34, f"tube {TUBE[1]:g} x {TUBE[0]:g} inside; "
             f"empty holders {width:g} x {stack:g}", 13, grey))

    # --- Right: the part from above, with the fuse and leads ---------------------------------
    s2 = 6.0
    ax, ay = 700.0, 310.0                                   # z = 0 end of the cradle, on its axis

    def Q(z, x):
        return ax + z * s2, ay + x * s2

    o.append(text(ax + BODY_LEN / 2 * s2, 100, "From the open face of the holder", 15, ink, 700))
    pad = (PACK[2] - BODY_LEN) / 2
    (a, b), (c, d) = Q(-pad, -CELL_PITCH * 1.5), Q(BODY_LEN + pad, CELL_PITCH / 2)
    o.append(f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{d - b:.1f}" fill="#3a4046" '
             f'fill-opacity="0.25" stroke="{ink}" stroke-width="1.2"/>')
    (a, b), (c, d) = Q(0, -CELL_PITCH - CELL_DIA / 2), Q(CELL_LEN, -CELL_PITCH + CELL_DIA / 2)
    o.append(f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{d - b:.1f}" rx="6" fill="#7fb3d5" '
             f'stroke="{ink}" stroke-width="1.4"/>')
    o.append(text((a + c) / 2, (b + d) / 2 + 5, "cell", 13, ink, 700))
    top = part.rotate((90.0, 0.0, 0.0)).project()            # looking down the part's y axis
    for poly in top.to_polygons():
        pts = " ".join("%.1f,%.1f" % Q(-zz, xx) for xx, zz in poly)
        o.append(f'<polygon points="{pts}" fill="{tan}" stroke="{ink}" stroke-width="1.4"/>')
    z0 = (BODY_LEN - FUSE_LEN) / 2
    (a, b), (c, d) = Q(z0, -FUSE_DIA / 2), Q(z0 + FUSE_LEN, FUSE_DIA / 2)
    o.append(f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{d - b:.1f}" rx="10" fill="#30343a" '
             f'stroke="{ink}" stroke-width="1.2"/>')
    o.append(text((a + c) / 2, (b + d) / 2 + 5, "fuse holder", 13, "#ffffff", 700))
    for z_in, z_out in ((z0, -pad - 3), (z0 + FUSE_LEN, BODY_LEN + pad + 3)):   # leads
        (a, b), (c, d), (e, f) = Q(z_in, 0), Q(z_in + (4 if z_out < 0 else -4) * -1, -CELL_PITCH / 2), Q(z_out, -CELL_PITCH / 2)
        o.append(f'<path d="M{a:.1f},{b:.1f} Q{c:.1f},{b:.1f} {c:.1f},{d:.1f} L{e:.1f},{f:.1f}" fill="none" '
                 f'stroke="#d64545" stroke-width="{3.4 * s2 / 2:.1f}" stroke-linecap="round" stroke-linejoin="round"/>')
    lx, ly = Q(-pad - 3, -CELL_PITCH / 2)
    o.append(text(lx - 8, ly - 12, "to the pack's +", 13, red, 700, "end"))
    o.append(text(lx - 8, ly + 6, "joint (deep end)", 13, red, 700, "end"))
    rx, ry = Q(BODY_LEN + pad + 3, -CELL_PITCH / 2)
    o.append(text(rx + 8, ry - 12, "fused +, to the", 13, red, 700, "start"))
    o.append(text(rx + 8, ry + 6, "plug (door end)", 13, red, 700, "start"))
    px, py = Q(BODY_LEN / 2, CELL_PITCH / 2)
    o.append(text(px, py + 24, f"cradle {BODY_LEN:g} long, {BODY_DIA:g} across; "
             f"fuse channel {2 * CH_R:g} wide, mouth {MOUTH:g}", 13, grey))

    notes = ["Three cells and the fuse fill the four bays. The fuse sits entirely below the level of the cell tops.",
             "Leads leave through the open pockets at each end, run in the valley beside the neighbouring cell and "
             "cross the holder's end wall between the contact tabs.",
             "Put the pack's minus end at the door, so the fused + lead and the minus lead both end there.",
             "Assumed, not measured: 20 mm between bay centres; the fuse holder is fattest at or near its middle.",
             f"Print flat side down, channel up, no supports. Printed size {BODY_LEN:g} x {BODY_DIA:g} x "
             f"{part.bounding_box()[4] - FLAT_Y:.1f} mm."]
    for i, n in enumerate(notes):
        o.append(f'<text x="24" y="{620 + i * 26}" font-size="15" fill="{ink}">{n}</text>')
    o.append("</svg>")
    path.write_text("\n".join(o))


if __name__ == "__main__":
    out = HERE / "out"
    out.mkdir(exist_ok=True)
    part = build()
    printed = for_printing(part)
    n = write_stl(printed, out / "fuse_cradle.stl")
    write_svg(part, out / "fuse_cradle.svg")
    lo_x, lo_y, lo_z, hi_x, hi_y, hi_z = printed.bounding_box()
    print(f"{n} triangles, status {part.status()}, volume {part.volume():.0f} mm3, "
          f"{hi_x - lo_x:.1f} x {hi_y - lo_y:.1f} x {hi_z - lo_z:.1f} mm as printed")
    cell = m3.Manifold.cylinder(CELL_LEN, CELL_DIA / 2, CELL_DIA / 2, N)
    seated = (part ^ fuse()).volume()
    print(f"outside a cell's envelope: cradle {(part - cell).volume():.2f} mm3, fuse {(fuse() - cell).volume():.2f} mm3; "
          f"fuse seated overlaps the cradle by {seated:.2f} mm3")
    print(f"fuse top {CELL_DIA / 2 - CH_Y - FUSE_DIA / 2:.2f} mm below the cell tops; floor under the fuse "
          f"{CH_Y - CH_R - FLAT_Y:.2f} mm; lips close {SNAP:g} mm over the fuse, {LIP_Y - CH_Y:.2f} mm above its axis; "
          f"lead pockets {END:.1f} mm long, floor {WIRE_FLOOR:g}")
