"""Carrier for the DFR0446 charge module, for the rails in the rev07 insert.

    pip install manifold3d numpy
    python3 cad/insert/module_carrier.py
        -> cad/insert/out/module_carrier.stl  (and module_carrier.svg, a fit check)

The rev07 rails grip a bare board by its two long edges, and the real module
has its battery socket overhanging one of those edges and both USB sockets
right beside them, so it cannot go in the slots. This carrier does:

  * a tongue slides into the existing rail slots;
  * a deck sits above the rails, and the module is mounted on it, clear of them;
  * the module is held by an M3 x 6 screw through its mounting hole, a lip over
    its free edge on the battery-socket side, and a stop between the two USB
    sockets;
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
# ESTIMATES from photos until the board is measured; C, D, E and K matter most.
A = 30.0     # board width
B = 35.0     # board length
C = 3.0      # mounting hole diameter
D = 3.2      # hole centre to the side edge
E = 4.5      # hole centre to the top edge
F = 1.5      # battery socket overhang past the side edge
G = 1.8      # top edge to the start of the battery socket
H = 12.8     # top edge to the end of the battery socket
J = 16.4     # side edge to the far side of the big USB socket
K = 4.5      # gap between the two USB sockets
L = 4.5      # big USB socket overhang past the bottom edge
M = 2.3      # micro USB overhang past the bottom edge
N = 7.0      # tallest part above the board
P = 1.0      # tallest solder point on the back
Q = 1.6      # board thickness
USB_A_TOP = 21.7      # top edge to where the big USB socket starts (ESTIMATE)
BAT_PAD_END = 15.9    # top edge to the end of the BAT- pad on the socket side (ESTIMATE)

# --- Insert rev07 (from insert.py) ----------------------------------------------------
BAY_Y = (-15.41, 17.59)
TUBE_WALL_X = -11.0
SLOT_X = -29.0                    # centre plane of the rail slots
SLOT_W = 2.2
BOARD_EDGE = ((BAY_Y[0] + BAY_Y[1]) / 2 - 15.0, (BAY_Y[0] + BAY_Y[1]) / 2 + 15.0)   # slots made for a 30 mm board
RAIL_INNER = (BAY_Y[0] + 3.5, BAY_Y[1] - 3.5)
RAIL_TOP_X = -26.0
SLOT_Z = (-61.0, -26.0)           # slot runs from the stop at -26 down to the rail's end

# --- Carrier ----------------------------------------------------------------------------
TONGUE_T = 1.6
DECK_T = 3.4                      # with the pad, exactly swallows an M3 x 6 through a 1.6 mm board
PAD_H = max(P, 1.0)               # board stands this far off the deck (room for solder points)
WALL_CLEAR = 0.7                  # battery socket to the bay wall
PILOT = 2.6                       # M3 self-tapping into plastic
FENCE_T, LIP = 1.2, 1.0
END_PAST_USB = 1.0

X_TONGUE = (SLOT_X - TONGUE_T / 2, SLOT_X + TONGUE_T / 2)
X_DECK0 = RAIL_TOP_X + 0.4
X_DECK1 = X_DECK0 + DECK_T
X_BACK = X_DECK1 + PAD_H          # back face of the board
X_FRONT = X_BACK + Q
Y0 = BAY_Y[0] + WALL_CLEAR + F    # board's battery-socket edge
Z0 = SLOT_Z[1] - 1.5              # board's top edge
Z_END = Z0 - B - L - END_PAST_USB


def box(x, y, z):
    return m3.Manifold.cube([x[1] - x[0], y[1] - y[0], z[1] - z[0]]).translate((x[0], y[0], z[0]))


def uv(u, v):
    """Module (u, v) ranges -> insert (y, z) ranges."""
    return (Y0 + u[0], Y0 + u[1]), (Z0 - v[1], Z0 - v[0])


def wedge(x, y, z_lo, z_hi, rise_toward_low_z=True):
    """A 45-degree ramp in x over z, for faces that would otherwise overhang."""
    xa, xb = x
    pts = []
    for yy in y:
        pts += [(xa, yy, z_lo), (xa, yy, z_hi)]
        pts.append((xb, yy, z_lo if rise_toward_low_z else z_hi))
    return m3.Manifold.hull_points(pts)


def carrier():
    z = (Z_END, SLOT_Z[1])
    tongue = box(X_TONGUE, (BOARD_EDGE[0] + 0.1, BOARD_EDGE[1] - 0.1), z)
    web = box((X_TONGUE[1] - 0.01, X_DECK0 + 0.01), (RAIL_INNER[0] + 0.4, RAIL_INNER[1] - 0.4), z)
    deck = box((X_DECK0, X_DECK1), (BAY_Y[0] + 0.5, BAY_Y[1] - 0.5), z)
    # Open the deck under the big USB socket so wires can be soldered on the back there.
    ty, tz = uv((-0.3, J + 0.8), (USB_A_TOP - 0.6, B + L + END_PAST_USB + 1))
    deck -= box((X_DECK0 - 0.01, X_DECK1 + 1), (BAY_Y[0], ty[1]), (tz[0], tz[1]))
    part = tongue + web + deck

    pad = (X_DECK1 - 0.01, X_BACK)
    # Support ribs where the board's back is bare, and a boss under the mounting hole.
    hole_u = A - D
    k_mid = J + K / 2
    for u, v in (((6.5, 8.5), (1.0, USB_A_TOP - 4.5)), ((k_mid - 0.9, k_mid + 0.9), (1.0, B)),
                 ((hole_u - 3.2, min(A + 0.2, hole_u + 3.4)), (max(0.8, E - 3.3), E + 3.3))):
        y, zz = uv(u, v)
        part += box(pad, y, zz)
    # Stop between the two USB sockets, just past the board's bottom edge (a ramp, so it prints).
    y, zz = uv((k_mid - 0.9, k_mid + 0.9), (B + 0.3, B + 0.3 + (X_FRONT - X_BACK) + 0.4))
    part += wedge((X_BACK - 0.01, X_FRONT), y, zz[0], zz[1], rise_toward_low_z=True)

    # Fence and lip on the battery-socket side, between the BAT- pad and the big USB socket.
    fy = (Y0 - 0.3 - FENCE_T, Y0 - 0.3)
    v_f = (H + 0.5, USB_A_TOP - 0.7)
    _, fz = uv((0, 0), v_f)
    part += box((X_DECK1 - 0.01, X_FRONT), fy, fz)
    part += wedge((X_DECK1 - 0.01, X_FRONT), fy, fz[1], fz[1] + (X_FRONT - X_DECK1), rise_toward_low_z=True)
    v_l = (BAT_PAD_END + 1.1, USB_A_TOP - 0.7)
    _, lz = uv((0, 0), v_l)
    lx = (X_FRONT + 0.3, X_FRONT + 1.8)
    ly = (fy[0], Y0 + LIP)
    part += box((X_FRONT - 0.01, lx[1]), fy, lz)                    # fence carried up to the lip
    part += box(lx, ly, lz)
    part += wedge(lx, ly, lz[1], lz[1] + 1.5, rise_toward_low_z=True).translate((0, 0, 0))

    # A snug strip on the tongue's back face at the trailing end, so it stays put in the slots.
    part += box((X_TONGUE[0] - 0.25, X_TONGUE[0] + 0.01), (BOARD_EDGE[0] + 0.3, BOARD_EDGE[1] - 0.3),
                (SLOT_Z[0] + 1.0, SLOT_Z[0] + 9.0))

    # Pilot hole for the M3 screw, through the boss and the deck.
    hy, hz = Y0 + hole_u, Z0 - E
    hole = m3.Manifold.cylinder(X_BACK - X_DECK0 + 1.0, PILOT / 2, PILOT / 2, 32).rotate((0, 90, 0)).translate(
        (X_DECK0 - 0.5, hy, hz))
    return part - hole


def module():
    """The module's bulk, for the fit check and the drawing."""
    def comp(u, v, h):
        y, z = uv(u, v)
        return box((X_FRONT, X_FRONT + h), y, z)
    y, z = uv((0, A), (0, B))
    board = box((X_BACK, X_FRONT), y, z)
    parts = [board,
             comp((-F, 8.3), (G, H), 6.0),                       # battery socket
             comp((13.1, 21.1), (0.3, 8.1), 4.0),                # coil
             comp((0.5, J), (USB_A_TOP, B + L), N),              # big USB socket
             comp((J + K, 29.1), (29.8, B + M), 3.0)]            # micro USB
    out = parts[0]
    for p in parts[1:]:
        out += p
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
    views = [("Across the bay, at the mounting screw", Z0 - E), ("Across the bay, at the lip", Z0 - (USB_A_TOP - 2.0)),
             ("Across the bay, at the big USB socket", Z0 - (USB_A_TOP + 5.0))]
    w, h = 1320, 560
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" '
         f'font-family="Inter, \'DejaVu Sans\', Arial, sans-serif"><rect width="{w}" height="{h}" fill="#fff"/>',
         '<text x="24" y="40" font-size="26" font-weight="700" fill="#1c2321">Charge-module carrier in the insert\'s side bay</text>',
         '<text x="24" y="66" font-size="15" fill="#5f6b66">Cuts across the bay, looking from the deep end. '
         'Grey: insert (rails at the bottom, battery tube at the top). Orange: carrier. Green: module.</text>']
    for k, (title, z) in enumerate(views):
        cx, cy = 208 + k * 436, 470

        def path_of(solid, fill, op=1.0):
            polys = solid.slice(z).to_polygons()
            d = "".join("M" + " L".join("%.1f,%.1f" % (cx + p[1] * s, cy - (p[0] + 32.0) * s) for p in poly) + " Z "
                        for poly in polys)
            return f'<path d="{d}" fill="{fill}" fill-opacity="{op}" fill-rule="evenodd" stroke="#1c2321" stroke-width="1.2"/>'

        clip = box((-35.0, -8.5), (-17.6, 19.8), (z - 1, z + 1))
        o.append(path_of(insert ^ clip, "#b4bac0"))
        o.append(path_of(car, "#f2a23c"))
        o.append(path_of(mod, "#4c9a6a", 0.85))
        o.append(f'<text x="{cx - 12}" y="{150}" font-size="16" font-weight="700" fill="#1c2321" '
                 f'text-anchor="middle">{title}</text>')
    o.append("</svg>")
    path.write_text("\n".join(o))


if __name__ == "__main__":
    out = HERE / "out"
    out.mkdir(exist_ok=True)
    car, mod = carrier(), module()
    insert = load_stl(out / "RedLight_Insert_rev07.stl")
    clash_car = (car ^ insert).volume()
    clash_mod = (mod ^ insert).volume()
    clash_self = (car ^ mod).volume()
    n = write_stl(for_printing(car), out / "module_carrier.stl")
    write_svg(out / "module_carrier.svg", insert, car, mod)
    lo_x, lo_y, lo_z, hi_x, hi_y, hi_z = for_printing(car).bounding_box()
    print(f"{n} triangles, status {car.status()}, volume {car.volume():.0f} mm3, "
          f"{hi_x - lo_x:.1f} x {hi_y - lo_y:.1f} x {hi_z - lo_z:.1f} mm as printed")
    print(f"overlap with the insert: carrier {clash_car:.2f} mm3, module {clash_mod:.2f} mm3; "
          f"carrier with module {clash_self:.2f} mm3")
    print(f"tallest part to the tube wall: {TUBE_WALL_X - (X_FRONT + N):.2f} mm; "
          f"battery socket to the bay wall: {Y0 - F - BAY_Y[0]:.2f} mm; "
          f"board edge to the far bay wall: {BAY_Y[1] - (Y0 + A):.2f} mm")
