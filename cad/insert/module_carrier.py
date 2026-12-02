"""Carrier for the DFR0446 charge module, for the rails in the rev07 insert.

    pip install manifold3d numpy
    python3 cad/insert/module_carrier.py
        -> cad/insert/out/module_carrier.stl  (and module_carrier.svg, a fit check)

The rev07 rails grip a bare board by its two long edges, and the real module
has sockets right beside those edges, so it cannot go in the slots. This
carrier does:

  * a tongue slides into the existing rail slots;
  * a deck sits above the rails, and the module is mounted on it, clear of them;
  * a printed pin goes through the module's 2.4 mm mounting hole (too small for
    an M3 screw), and an M3 x 6 screw beside the board's top edge clamps that
    corner down with its head;
  * a lip holds the board's free edge on the battery-socket side, and a stop
    sits between the two USB sockets;
  * the deck is cut away under the big USB socket so wires can be soldered to
    the back of the board there.

It prints standing on its collar end (the end with the screw boss), with no
supports. The script checks that the carrier and the module's bulk do not
intersect the insert.

Coordinates are the insert's: x toward the battery tube, y across the side
bay, z along the insert (flange at +, deep end at -73). On the module, u runs
from the battery-socket edge across the board and v from the top edge (hole
and battery socket) toward the USB sockets.
"""
from pathlib import Path
import struct

import manifold3d as m3
import numpy as np

HERE = Path(__file__).parent

# --- Module, measured (letters as on the measurement sheet) -----------------------
A = 30.2     # board width
B = 35.0     # board length
C = 2.4      # mounting hole diameter
D = 3.2      # hole centre to the side edge
E = 3.2      # hole centre to the top edge
F = -0.7     # battery socket past the side edge (negative: it stops short of the edge)
G = 4.4      # top edge to the start of the battery socket
H = 12.5     # top edge to the end of the battery socket
J = 15.8     # side edge to the far side of the big USB socket
K = 4.2      # gap between the two USB sockets
L = 0.0      # big USB socket overhang past the bottom edge
M = 0.9      # micro USB overhang past the bottom edge
N = 7.8      # tallest part above the board
P = 2.2      # tallest solder point on the back
Q = 1.5      # board thickness
# Not measured; estimated from photos. Only the lip's position depends on them.
USB_A_TOP = 21.0      # top edge to where the big USB socket starts
BAT_PAD_END = 15.9    # top edge to the end of the BAT- pad on the socket side

# --- Insert rev07 (from insert.py) ----------------------------------------------------
BAY_Y = (-15.41, 17.59)
TUBE_WALL_X = -11.0
SLOT_X = -29.0                    # centre plane of the rail slots
BOARD_EDGE = ((BAY_Y[0] + BAY_Y[1]) / 2 - 15.0, (BAY_Y[0] + BAY_Y[1]) / 2 + 15.0)   # slots made for a 30 mm board
RAIL_INNER = (BAY_Y[0] + 3.5, BAY_Y[1] - 3.5)
RAIL_TOP_X = -26.0
SLOT_Z = (-61.0, -26.0)           # slot runs from the stop at -26 down to the rail's end

# --- Carrier ----------------------------------------------------------------------------
TONGUE_T = 1.6
DECK_T = 1.8
PAD_H = P + 0.1                   # board stands this far off the deck, clear of every solder point
PILOT = 2.6                       # M3 self-tapping into plastic
SCREW_LEN = 6.0
SCREW_FROM_EDGE = 1.85            # clamp screw centre, beyond the board's top edge
HEAD_DIA = 5.5                    # M3 pan or cap head
PIN_DIA = C - 0.4                 # printed pin through the mounting hole
FENCE_T, LIP = 1.2, 1.0
END_PAST_USB = 1.0

X_TONGUE = (SLOT_X - TONGUE_T / 2, SLOT_X + TONGUE_T / 2)
X_DECK0 = RAIL_TOP_X + 0.4
X_DECK1 = X_DECK0 + DECK_T
X_BACK = X_DECK1 + PAD_H          # back face of the board
X_FRONT = X_BACK + Q
Y0 = BAY_Y[0] + 0.4 + FENCE_T + 0.3 + max(F, 0.0)    # board's battery-socket edge
BOSS_V = (-(SCREW_FROM_EDGE + PILOT / 2 + 1.5), -0.15)  # clamp boss, beyond the top edge
Z0 = SLOT_Z[1] + BOSS_V[0]        # board's top edge
Z_END = Z0 - B - max(L, M) - END_PAST_USB
HOLE_U = A - D
SCREW_U = HOLE_U - 0.8
K_MID = J + K / 2


def box(x, y, z):
    return m3.Manifold.cube([x[1] - x[0], y[1] - y[0], z[1] - z[0]]).translate((x[0], y[0], z[0]))


def uv(u, v):
    """Module (u, v) ranges -> insert (y, z) ranges."""
    return (Y0 + u[0], Y0 + u[1]), (Z0 - v[1], Z0 - v[0])


def along_x(length, dia, x0, u, v, seg=32):
    """A cylinder whose axis runs along x, starting at x0, at module position (u, v)."""
    return m3.Manifold.cylinder(length, dia / 2, dia / 2, seg).rotate((0, 90, 0)).translate((x0, Y0 + u, Z0 - v))


def ramp(x, y, z_lo, z_hi):
    """A 45-degree ramp in x, full height at z_lo and nothing at z_hi (z_hi is nearer the bed)."""
    pts = []
    for yy in y:
        pts += [(x[0], yy, z_lo), (x[0], yy, z_hi), (x[1], yy, z_lo)]
    return m3.Manifold.hull_points(pts)


def carrier():
    z = (Z_END, SLOT_Z[1])
    tongue = box(X_TONGUE, (BOARD_EDGE[0] + 0.1, BOARD_EDGE[1] - 0.1), z)
    web = box((X_TONGUE[1] - 0.01, X_DECK0 + 0.01), (RAIL_INNER[0] + 0.4, RAIL_INNER[1] - 0.4), z)
    deck = box((X_DECK0, X_DECK1), (BAY_Y[0] + 0.5, BAY_Y[1] - 0.5), z)
    # Open the deck under the big USB socket so wires can be soldered on the back there.
    ty, tz = uv((-0.3, J + 0.8), (USB_A_TOP - 0.6, B + 50))
    deck -= box((X_DECK0 - 0.01, X_DECK1 + 1), (BAY_Y[0], ty[1]), tz)
    part = tongue + web + deck

    pad = (X_DECK1 - 0.01, X_BACK)
    # Support ribs where the board's back is bare, and a seat under the mounting hole.
    # They all start at the carrier's collar end, which is on the bed when printing, so none overhangs.
    for u, v in (((6.5, 8.5), (BOSS_V[0], USB_A_TOP - 4.5)), ((K_MID - 0.9, K_MID + 0.9), (BOSS_V[0], B)),
                 ((HOLE_U - 3.0, A + 0.2), (BOSS_V[0], E + 3.0))):
        y, zz = uv(u, v)
        part += box(pad, y, zz)
    # Pin through the mounting hole: it fixes the board's position.
    part += along_x(Q + 0.3 + 0.01, PIN_DIA, X_BACK - 0.01, HOLE_U, E)
    # Clamp boss beyond the top edge, flush with the board's face. Its screw head overlaps the board.
    y, zz = uv((SCREW_U - 3.2, min(A + 0.2, SCREW_U + 3.2)), BOSS_V)
    part += box((X_DECK1 - 0.01, X_FRONT), y, zz)
    # Stop between the two USB sockets, just past the board's bottom edge (a ramp, so it prints).
    y, zz = uv((K_MID - 0.9, K_MID + 0.9), (B + 0.3, B + 0.3 + (X_FRONT - X_BACK) + 0.4))
    part += ramp((X_BACK - 0.01, X_FRONT), y, zz[0], zz[1])

    # Fence and lip on the battery-socket side, between the BAT- pad and the big USB socket.
    fy = (Y0 - 0.3 - FENCE_T, Y0 - 0.3)
    _, fz = uv((0, 0), (H + 0.5, USB_A_TOP - 0.7))
    part += box((X_DECK1 - 0.01, X_FRONT), fy, fz)
    part += ramp((X_DECK1 - 0.01, X_FRONT), fy, fz[1], fz[1] + (X_FRONT - X_DECK1))
    _, lz = uv((0, 0), (BAT_PAD_END + 1.1, USB_A_TOP - 1.0))
    lx = (X_FRONT + 0.3, X_FRONT + 1.8)
    ly = (fy[0], Y0 + LIP)
    part += box((X_FRONT - 0.01, lx[1]), fy, lz)                    # fence carried up to the lip
    part += box(lx, ly, lz)
    part += ramp(lx, ly, lz[1], lz[1] + 1.5)

    # A snug strip on the tongue's back face at the trailing end, so it stays put in the slots.
    part += box((X_TONGUE[0] - 0.25, X_TONGUE[0] + 0.01), (BOARD_EDGE[0] + 0.3, BOARD_EDGE[1] - 0.3),
                (SLOT_Z[0] + 1.0, SLOT_Z[0] + 9.0))

    # Pilot hole for the clamp screw: down through the boss and deck into the web, never the tongue.
    depth = SCREW_LEN + 1.0
    assert X_FRONT - depth > X_TONGUE[1] + 0.4, "pilot would reach the tongue"
    return part - along_x(depth + 0.01, PILOT, X_FRONT - depth, SCREW_U, -SCREW_FROM_EDGE)


def module():
    """The module's bulk, for the fit check and the drawing."""
    def comp(u, v, h):
        y, z = uv(u, v)
        return box((X_FRONT, X_FRONT + h), y, z)
    y, z = uv((0, A), (0, B))
    out = box((X_BACK, X_FRONT), y, z) - along_x(Q + 2, C, X_BACK - 1, HOLE_U, E)
    for p in (comp((-F, 8.5), (G, H), 6.0),                       # battery socket
              comp((13.1, 21.1), (0.3, 8.1), 4.0),                # coil (estimated)
              comp((J - 13.2, J), (USB_A_TOP, B + L), N),         # big USB socket
              comp((J + K, J + K + 8.0), (29.5, B + M), 3.0)):    # micro USB
        out += p
    # Screw head, to show the clamp.
    out += along_x(2.0, HEAD_DIA, X_FRONT + 0.02, SCREW_U, -SCREW_FROM_EDGE)
    return out


def load_stl(path):
    b = open(path, "rb").read()
    n = struct.unpack("<I", b[80:84])[0]
    idx, verts, tris = {}, [], []
    for i in range(n):
        o = 84 + i * 50 + 12
        t = []
        for k in range(3):
            v = tuple(round(c, 4) for c in struct.unpack("<3f", b[o + k * 12:o + k * 12 + 12]))
            if v not in idx:
                idx[v] = len(verts)
                verts.append(v)
            t.append(idx[v])
        if len(set(t)) == 3:
            tris.append(t)
    return m3.Manifold(m3.Mesh(np.array(verts, dtype=np.float32), np.array(tris, dtype=np.uint32)))


def write_stl(part, path):
    mesh = part.to_mesh()
    verts, tris = mesh.vert_properties, mesh.tri_verts
    with open(path, "wb") as f:
        f.write(b"Redlight charge-module carrier".ljust(80, b" "))
        f.write(struct.pack("<I", len(tris)))
        for t in tris:
            a, b, c = (verts[i][:3] for i in t)
            u, v = b - a, c - a
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            k = sum(x * x for x in n) ** 0.5 or 1.0
            f.write(struct.pack("<12fH", *[x / k for x in n], *a, *b, *c, 0))
    return len(tris)


def for_printing(part):
    """Stand it on its collar end: rotate half a turn about x, then drop onto the bed."""
    p = part.rotate((180.0, 0.0, 0.0))
    lo = p.bounding_box()
    return p.translate((-lo[0], -lo[1], -lo[2]))


def write_svg(path, insert, car, mod):
    s = 11.5
    views = [("At the mounting pin", Z0 - E), ("At the lip", Z0 - (USB_A_TOP - 2.5)),
             ("At the big USB socket", Z0 - (USB_A_TOP + 5.0))]
    w, h = 1320, 1020
    ink, muted = "#1c2321", "#5f6b66"
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" '
         f'font-family="Inter, \'DejaVu Sans\', Arial, sans-serif"><rect width="{w}" height="{h}" fill="#fff"/>',
         f'<text x="24" y="40" font-size="26" font-weight="700" fill="{ink}">Charge-module carrier in the insert\'s side bay</text>',
         f'<text x="24" y="66" font-size="15" fill="{muted}">Grey: insert. Orange: carrier. Green: module and the '
         f'clamp screw\'s head. Top row: cuts across the bay, seen from the deep end (rails at the bottom, battery tube at the top).</text>']
    for k, (title, z) in enumerate(views):
        cx, cy = 208 + k * 436, 400

        def path_of(solid, fill, op=1.0):
            polys = solid.slice(z).to_polygons()
            d = "".join("M" + " L".join("%.1f,%.1f" % (cx + p[1] * s, cy - (p[0] + 32.0) * s) for p in poly) + " Z "
                        for poly in polys)
            return f'<path d="{d}" fill="{fill}" fill-opacity="{op}" fill-rule="evenodd" stroke="{ink}" stroke-width="1.2"/>'

        clip = box((-35.0, -8.5), (-17.6, 19.8), (z - 1, z + 1))
        o.append(path_of(insert ^ clip, "#b4bac0"))
        o.append(path_of(car, "#f2a23c"))
        o.append(path_of(mod, "#4c9a6a", 0.85))
        o.append(f'<text x="{cx - 12}" y="{118}" font-size="16" font-weight="700" fill="{ink}" text-anchor="middle">{title}</text>')
    # Plan view: looking at the module's face (from the battery tube side). u to the right, v downward.
    px, py, ps = 150.0, 545.0, 10.0

    def plan(solid, x, fill, op=1.0):
        # Slice at constant x: rotate so x becomes z.
        polys = solid.rotate((0.0, -90.0, 0.0)).slice(x).to_polygons()
        d = "".join("M" + " L".join("%.1f,%.1f" % (px + (p[1] - Y0 + 3) * ps, py + (Z0 - (-p[0]) + 6) * ps) for p in poly) + " Z "
                    for poly in polys)
        return f'<path d="{d}" fill="{fill}" fill-opacity="{op}" fill-rule="evenodd" stroke="{ink}" stroke-width="1.2"/>'

    o.append(f'<text x="24" y="530" font-size="16" font-weight="700" fill="{ink}">Face-on view, cut just above the board</text>')
    o.append(plan(car, X_FRONT + 0.6, "#f2a23c"))
    o.append(plan(car, X_BACK - 0.3, "#f2a23c", 0.35))
    o.append(plan(mod, X_FRONT + 0.6, "#4c9a6a", 0.8))
    o.append(plan(mod, X_FRONT - 0.5, "#4c9a6a", 0.25))
    notes = [("Tongue", "slides into the existing rail slots, up to their stop."),
             ("Deck", "sits above the rails; the module mounts on it."),
             ("Pin", f"{PIN_DIA:g} mm, through the module's {C:g} mm mounting hole. Fixes its position."),
             ("Clamp screw", f"M3 x {SCREW_LEN:g} beside the top edge; its head overlaps the board "
                             f"by {HEAD_DIA / 2 - SCREW_FROM_EDGE:.1f} mm."),
             ("Lip", "hooks over the board's free edge between the BAT- pad and the big USB socket."),
             ("Stop", "between the two USB sockets, against the bottom edge."),
             ("Wire gap", "the deck is open under the big USB socket for the wires on the back."),
             ("To tube wall", f"{TUBE_WALL_X - (X_FRONT + N):.1f} mm from the tallest part."),
             ("To bay walls", f"{Y0 - BAY_Y[0]:.1f} mm and {BAY_Y[1] - (Y0 + A):.1f} mm from the board's edges."),
             ("Tan areas", "where the board's back rests on the carrier; these must be free of solder points.")]
    y = 560
    for head, body in notes:
        o.append(f'<text x="640" y="{y}" font-size="15" font-weight="700" fill="{ink}">{head}</text>')
        o.append(f'<text x="760" y="{y}" font-size="14" fill="{muted}">{body}</text>')
        y += 30
    o.append("</svg>")
    path.write_text("\n".join(o))


if __name__ == "__main__":
    out = HERE / "out"
    out.mkdir(exist_ok=True)
    car, mod = carrier(), module()
    insert = load_stl(out / "RedLight_Insert_rev07.stl")
    n = write_stl(for_printing(car), out / "module_carrier.stl")
    write_svg(out / "module_carrier.svg", insert, car, mod)
    lo_x, lo_y, lo_z, hi_x, hi_y, hi_z = for_printing(car).bounding_box()
    print(f"{n} triangles, status {car.status()}, volume {car.volume():.0f} mm3, "
          f"{hi_x - lo_x:.1f} x {hi_y - lo_y:.1f} x {hi_z - lo_z:.1f} mm as printed")
    print(f"overlap with the insert: carrier {(car ^ insert).volume():.2f} mm3, module {(mod ^ insert).volume():.2f} mm3; "
          f"carrier with module {(car ^ mod).volume():.2f} mm3")
    print(f"tallest part to the tube wall: {TUBE_WALL_X - (X_FRONT + N):.2f} mm; "
          f"board to the bay walls: {Y0 - BAY_Y[0]:.2f} and {BAY_Y[1] - (Y0 + A):.2f} mm; "
          f"carrier z {Z_END:.1f} to {SLOT_Z[1]:.1f}; screw head overlap {HEAD_DIA / 2 - SCREW_FROM_EDGE:.2f} mm")
