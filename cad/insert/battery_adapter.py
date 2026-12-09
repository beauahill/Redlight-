"""Battery adapter: a sled that stops the pack at the far end of the insert's tube.

    pip install manifold3d
    python3 cad/insert/battery_adapter.py
        -> cad/insert/out/battery_adapter.stl  (and a .svg showing how it sits)

The insert's battery tube is a straight bore, open at the far end. The only
stop there is four thin corner webs (0.5 mm thick, 7 mm legs), and the pack's
chamfered corners slide past them. This sled goes in with the pack:

  * two bars across the far end sit on the corner webs, over their whole area;
  * a frame hangs from the bars through the opening between the webs, and the
    pack's end face rests on its two side strips, so the sled adds nothing to
    the pack's length;
  * the middle of the frame is open for the wiring on the pack's end face;
  * two rails run along one open face of the pack, above the holder's side
    walls, to a cross bar and a pull tab at the door end.

Lay the pack on the sled with its far end on the frame, slide both in through
the door opening, fold the pull tab over the pack's end and fit the door. Pull
the tab to bring the pack out.

It prints rails down (the face that runs along the tube wall on the bed), no
supports.

All dimensions in mm. Sled coordinates: u across the pack's width, v across
the two stacked holders, w along the tube from the top of the corner webs
toward the door. In the insert, u = x - 12, v = y, w = z + 72.5.
"""
from pathlib import Path
import struct

import numpy as np
import manifold3d as m3

HERE = Path(__file__).parent

# --- Insert rev07, from the model -------------------------------------------------
BORE_U, BORE_V = 41.5, 42.5       # battery tube inside
BORE_CENTRE_X = 12.0
WEB_TOP_Z = -72.5                 # corner webs: z -73.0 to -72.5
WEB_LEG = 7.0                     # each web is a 7 x 7 triangle in a corner of the bore
FLANGE_FACE_Z = 4.9

# --- Measured on the pack ----------------------------------------------------------
PACK_U, PACK_V, PACK_LEN = 40.1, 32.5, 77.6     # two empty holders back to back

# --- Assumed (not measured) ---------------------------------------------------------
CELL_DIA = 18.4
CELL_PITCH = 20.0                 # bay centre to bay centre
HOLDER_FLOOR = 1.6                # thickness of each holder's floor
END_ZONE = 6.0                    # from the holder's end to where the cells start
DROP = 0.0                        # pack's end face this far below the top of the webs

# --- Part ----------------------------------------------------------------------------
FIT = 0.2                         # sled to the bore, each side
WEB_CLEAR = 0.3                   # frame to the webs' edges
OVER_HOLDER = 0.5                 # bars and rails above the holder's wall tops
FRAME_T = 1.5                     # frame thickness (hangs this far below the webs' top)
STRIP_W = 5.0                     # width of the pack's bearing on each side strip
BAR_LEN = 4.0                     # bars, along the tube
RAIL_W = 1.95                     # rails, across the pack
NOTCH_W = 9.0                     # lead notch in the bar on the open side
NOTCH_SKIN = 0.8                  # what is left over the notch
TAB_W, TAB_LEN, TAB_T = 12.0, 22.0, 0.6

HU, HV = BORE_U / 2 - FIT, BORE_V / 2 - FIT       # sled half-size
V0 = PACK_V / 2 + OVER_HOLDER                     # underside of bars and rails
WIN_U = PACK_U / 2 - STRIP_W                      # half-width of the frame's window
DIAMOND = BORE_U / 2 + BORE_V / 2 - WEB_LEG - WEB_CLEAR * 2 ** 0.5
W_END = PACK_LEN - DROP                           # pack's door end


def box(u0, u1, v0, v1, w0, w1):
    return m3.Manifold.cube([u1 - u0, v1 - v0, w1 - w0]).translate((u0, v0, w0))


def rect(u0, u1, v0, v1):
    return m3.CrossSection([[(u0, v0), (u1, v0), (u1, v1), (u0, v1)]])


def build():
    d = DIAMOND
    through = rect(-HU, HU, -HV, HV) ^ m3.CrossSection([[(d, 0), (0, d), (-d, 0), (0, -d)]])   # fits between the webs
    bands = through ^ (rect(-HU, HU, V0, HV) + rect(-HU, HU, -HV, -V0))
    strips = through - rect(-WIN_U, WIN_U, -HV, HV) - rect(-HU, HU, V0, HV) - rect(-HU, HU, -HV, -V0)
    frame = (bands.extrude(FRAME_T + DROP).translate((0, 0, -FRAME_T - DROP))
             + strips.extrude(FRAME_T).translate((0, 0, -FRAME_T - DROP)))

    bar = box(-HU, HU, V0, HV, 0, BAR_LEN)                        # rail side: sits on two webs
    wedge = m3.Manifold.hull_points([(u, v, w) for u in (-HU, HU)   # open side: sloped, prints unsupported
                                     for v, w in ((-HV, 0), (-V0, 0), (-HV, BAR_LEN))])
    notch = box(-NOTCH_W / 2, NOTCH_W / 2, -HV + NOTCH_SKIN, -V0 + 1, -FRAME_T - DROP - 1, BAR_LEN + 1)
    rails = box(HU - RAIL_W, HU, V0, HV, 0, W_END) + box(-HU, -HU + RAIL_W, V0, HV, 0, W_END)
    cross = box(-HU, HU, V0, HV, W_END - BAR_LEN, W_END)
    hole = m3.Manifold.cylinder(TAB_T + 2, 3.0, 3.0, 48).rotate((-90.0, 0, 0)).translate(
        (0, HV - TAB_T - 1, W_END + TAB_LEN - 6))
    tab = box(-TAB_W / 2, TAB_W / 2, HV - TAB_T, HV, W_END - 0.01, W_END + TAB_LEN) - hole
    return frame + bar + wedge - notch + rails + cross + tab


def pack():
    """Holders and cells as assumed, for the clearance check."""
    block = box(-PACK_U / 2, PACK_U / 2, -PACK_V / 2, PACK_V / 2, -DROP, W_END)
    cells = m3.Manifold()
    for su in (-1, 1):
        for sv in (-1, 1):
            cells += m3.Manifold.cylinder(PACK_LEN - 2 * END_ZONE, CELL_DIA / 2, CELL_DIA / 2, 64).translate(
                (su * CELL_PITCH / 2, sv * (HOLDER_FLOOR + CELL_DIA / 2), END_ZONE - DROP))
    return block, cells


def load_stl(path):
    b = open(path, "rb").read()
    n = struct.unpack("<I", b[80:84])[0]
    idx, verts, tris = {}, [], []
    for i in range(n):
        o = 84 + i * 50 + 12
        t = []
        for k in range(3):
            v = tuple(round(x, 4) for x in struct.unpack("<3f", b[o + k * 12:o + k * 12 + 12]))
            if v not in idx:
                idx[v] = len(verts)
                verts.append(v)
            t.append(idx[v])
        if len(set(t)) == 3:
            tris.append(t)
    return m3.Manifold(m3.Mesh(np.array(verts, dtype=np.float32), np.array(tris, dtype=np.uint32)))


def in_insert(part):
    return part.translate((BORE_CENTRE_X, 0, WEB_TOP_Z))


def for_printing(part):
    """Rails down: the face that runs along the tube wall on the bed."""
    return part.rotate((-90.0, 0.0, 0.0)).translate((0.0, FRAME_T + DROP, HV))


def write_stl(part, path):
    mesh = part.to_mesh()
    verts, tris = mesh.vert_properties, mesh.tri_verts
    with open(path, "wb") as fh:
        fh.write(b"Redlight battery adapter".ljust(80, b" "))
        fh.write(struct.pack("<I", len(tris)))
        for t in tris:
            a, b, c = (verts[i][:3] for i in t)
            p, q = b - a, c - a
            n = (p[1] * q[2] - p[2] * q[1], p[2] * q[0] - p[0] * q[2], p[0] * q[1] - p[1] * q[0])
            k = sum(x * x for x in n) ** 0.5 or 1.0
            fh.write(struct.pack("<12fH", *[x / k for x in n], *a, *b, *c, 0))
    return len(tris)


def write_svg(part, insert, path):
    ink, grey, red, tan, steel, blue = "#1c2321", "#5f6b66", "#c2185b", "#f2a23c", "#b9c2c9", "#7fb3d5"
    o = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1400 900" width="1400" height="900" '
         'font-family="Inter, \'DejaVu Sans\', Arial, sans-serif">',
         '<rect width="1400" height="900" fill="#ffffff"/>',
         f'<text x="24" y="40" font-size="26" font-weight="700" fill="{ink}">Battery adapter</text>',
         f'<text x="24" y="66" font-size="15" fill="{grey}">A sled that sits on the four corner webs at the far '
         'end of the tube, carries the pack, and pulls out with it.</text>']

    def text(x, y, msg, size=13, fill=ink, weight=400, anchor="middle"):
        return (f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
                f'text-anchor="{anchor}">{msg}</text>')

    def path_of(polys, fn, fill, extra=""):
        d = "".join("M" + " L".join("%.1f,%.1f" % fn(*p) for p in poly) + " Z " for poly in polys)
        return f'<path d="{d}" fill="{fill}" fill-rule="evenodd" stroke="{ink}" stroke-width="1.2" {extra}/>'

    def leader(x0, y0, x1, y1, msg, anchor="start"):
        return (f'<line x1="{x0:.1f}" y1="{y0:.1f}" x2="{x1:.1f}" y2="{y1:.1f}" stroke="{red}" stroke-width="1.4"/>'
                + text(x1 + (5 if anchor == "start" else -5), y1 + 4, msg, 13, red, 700, anchor))

    # --- Left: looking into the far end of the tube -------------------------------------------
    s = 9.0
    ox, oy = 280.0, 390.0

    def E(u, v):
        return ox + u * s, oy - v * s

    o.append(text(ox, 110, "The far end of the tube, seen from the door", 15, ink, 700))
    clip = box(-BORE_U / 2 - 4, BORE_U / 2 + 4, -BORE_V / 2 - 4, BORE_V / 2 + 4, -200, 200).translate((BORE_CENTRE_X, 0, 0))
    web_slice = (insert ^ clip).slice(WEB_TOP_Z - 0.2).to_polygons()
    o.append(path_of([[(x - BORE_CENTRE_X, y) for x, y in p] for p in web_slice], E, steel))
    o.append(path_of(part.slice(-FRAME_T / 2 - DROP).to_polygons(), E, tan))
    o.append(path_of(part.slice(BAR_LEN / 2).to_polygons(), E, "#d9822b", 'fill-opacity="0.85"'))
    (a, b), (c, d) = E(-PACK_U / 2, PACK_V / 2), E(PACK_U / 2, -PACK_V / 2)
    o.append(f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{d - b:.1f}" fill="none" stroke="{ink}" '
             f'stroke-width="1.4" stroke-dasharray="6 4"/>')
    o.append(text(ox, oy + 4, "open for the wiring", 13, ink, 700))
    o.append(text(ox, oy + 22, "on the pack's end", 13, ink, 700))
    px, py = E(BORE_U / 2 - 1.6, BORE_V / 2 - 1.6)
    o.append(leader(px, py, px + 60, py - 50, "corner web (insert)"))
    px, py = E(HU - 3.5, HV - 2.0)
    o.append(leader(px, py, px + 80, py + 6, "bar, sitting on the webs"))
    px, py = E(HU - 2.5, 4.0)
    o.append(leader(px, py, px + 70, py, "side strip: the pack rests here"))
    px, py = E(0, -HV + 0.4)
    o.append(leader(px, py + 4, px + 60, py + 46, "notch for the fuse lead"))
    px, py = E(-PACK_U / 2, -PACK_V / 2 + 3)
    o.append(leader(px, py, px - 20, py + 110, "holders (dashed)", "start"))

    # --- Right: section along the tube, through a rail ------------------------------------------
    s2 = 5.4
    ax, ay = 800.0, 390.0
    u_cut = HU - RAIL_W / 2

    def S(w, v):
        return ax + w * s2, ay - v * s2

    def section(solid, u0):
        """Cut at u = u0; returns polygons as (w, v)."""
        return [[(z, y) for z, y in p] for p in solid.rotate((0, 90.0, 0)).slice(-u0).to_polygons()]

    o.append(text(ax + 40 * s2, 110, "Cut along the tube, through a rail", 15, ink, 700))
    ins = (insert ^ box(BORE_CENTRE_X - 30, BORE_CENTRE_X + 30, -26, 26, -80, 10)).translate((-BORE_CENTRE_X, 0, -WEB_TOP_Z))
    o.append(path_of(section(ins, u_cut), S, steel))
    block, cells = pack()
    (a, b), (c, d) = S(-DROP, HOLDER_FLOOR + CELL_DIA), S(W_END, -HOLDER_FLOOR - CELL_DIA)
    (e, f), (g, h) = S(END_ZONE - DROP, 0), S(W_END - END_ZONE, 0)
    o.append(f'<rect x="{e:.1f}" y="{b:.1f}" width="{g - e:.1f}" height="{d - b:.1f}" rx="5" fill="{blue}" '
             f'fill-opacity="0.55" stroke="{ink}" stroke-width="1"/>')
    (a, b), (c, d) = S(-DROP, PACK_V / 2), S(W_END, -PACK_V / 2)
    o.append(f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{d - b:.1f}" fill="#3a4046" '
             f'fill-opacity="0.22" stroke="{ink}" stroke-width="1.2" stroke-dasharray="6 4"/>')
    o.append(text((a + c) / 2, (b + d) / 2 - 4, "holders (dashed), cells (blue)", 13, ink, 700))
    o.append(path_of(section(part, u_cut), S, tan))
    (a, b), (c, d) = S(W_END, HV), S(W_END + TAB_LEN, HV - TAB_T)
    o.append(f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{max(d - b, 3):.1f}" fill="{tan}" '
             f'stroke="{ink}" stroke-width="1.2"/>')
    px, py = S(-FRAME_T / 2, 6)
    o.append(leader(px, py, px - 40, py + 30, "frame, below the webs", "end"))
    px, py = S(-0.25, HV + 0.1)
    o.append(leader(px, py, px - 30, py - 50, "web", "end"))
    px, py = S(30, HV - 2)
    o.append(leader(px, py, px + 20, py - 60, "rail, above the holder wall"))
    px, py = S(W_END + TAB_LEN - 4, HV - 0.3)
    o.append(leader(px, py, px - 10, py - 70, "pull tab, folds over the pack's end", "end"))
    fx, _ = S(FLANGE_FACE_Z - WEB_TOP_Z, 0)
    _, fy0 = S(0, -BORE_V / 2 - 5)
    _, fy1 = S(0, -BORE_V / 2 - 1)
    o.append(text(fx - 4, fy0 + 20, "door end", 13, grey, 700, "end"))
    wx, _ = S(0, 0)
    o.append(text(wx + 4, fy0 + 20, "far end", 13, grey, 700, "start"))

    notes = ["The pack lies on the sled with its far end on the frame. Slide both in, fold the tab over, fit the door.",
             "Put the holder with the fuse cradle on the side away from the rails; its lead passes through the notch.",
             f"As drawn, the pack's end face is level with the top of the webs, so its door end is "
             f"{W_END + WEB_TOP_Z - FLANGE_FACE_Z:+.1f} mm from the flange face.",
             "Assumed, not measured: the corner webs printed; where the cells sit in the holders; the door has room "
             "for the pack's end and the folded tab.",
             f"Print rails down, no supports. Frame {FRAME_T:g} thick, rails {RAIL_W:g} x {HV - V0:.1f}, "
             f"tab {TAB_T:g} thick."]
    for i, n in enumerate(notes):
        o.append(f'<text x="24" y="{760 + i * 26}" font-size="15" fill="{ink}">{n}</text>')
    o.append("</svg>")
    path.write_text("\n".join(o))


if __name__ == "__main__":
    out = HERE / "out"
    out.mkdir(exist_ok=True)
    part = build()
    printed = for_printing(part)
    n = write_stl(printed, out / "battery_adapter.stl")
    lo_x, lo_y, lo_z, hi_x, hi_y, hi_z = printed.bounding_box()
    print(f"{n} triangles, status {part.status()}, volume {part.volume():.0f} mm3, "
          f"{hi_x - lo_x:.1f} x {hi_y - lo_y:.1f} x {hi_z - lo_z:.1f} mm as printed")
    insert = load_stl(out / "RedLight_Insert_rev07.stl")
    seated = in_insert(part)
    block, cells = pack()
    print(f"overlap with the insert: {(seated ^ insert).volume():.2f} mm3; pushed 0.2 mm further in: "
          f"{(seated.translate((0, 0, -0.2)) ^ insert).volume() / 0.2:.0f} mm2 of web under the bars")
    print(f"overlap with the holders: {(part ^ block).volume():.2f} mm3; with the cells: {(part ^ cells).volume():.2f} mm3; "
          f"pack bears on {(block ^ part.translate((0, 0, 0.2))).volume() / 0.2:.0f} mm2 of frame")
    print(f"frame ends {FRAME_T + DROP - 0.5:.1f} mm past the insert's far end; pack's door end at z = "
          f"{W_END + WEB_TOP_Z:.1f} (flange face {FLANGE_FACE_Z})")
    write_svg(part, insert, out / "battery_adapter.svg")
