"""Generate the Redlight replacement tower PCB, revision 3 (KiCad 7).

    python3 cad/pcb/make_pcb.py            # place parts, write redlight.kicad_pcb
    python3 cad/pcb/route.py               # autoroute, pour, DRC, gerbers

The board replaces the original "Red Light 2.0" PCB: same outline, the LED
strip tabs pass through six slots around the tower screw. The tower stands on
the top (F) side, and so do the tall parts: the tower side is hidden inside
the housing, while the speaker sits only 11 mm under the bottom side. The
bottom side carries just the angled TEST switch and wire pads.

Coordinates below are millimetres in a top view (looking at the tower side),
origin at the tower screw, +Y toward the end the old Imp module was on.
"""
import math
from pathlib import Path

import pcbnew

HERE = Path(__file__).parent
OUT = HERE / "redlight.kicad_pcb"
LIB = Path("/usr/share/kicad/footprints")

# --- Measured board geometry -------------------------------------------------
DIAMETER = 109.5
FLAT_WIDTH = 74.15
SCREW_HOLE = 4.2          # 4.0 measured on the original; a little clearance

# --- LED strip tabs ------------------------------------------------------------
STRIP_INSIDE_ACROSS = 13.6  # MEASURED: inside faces of opposite strips, narrowest point
TAB_WIDTH = 5.15          # MEASURED
TAB_THICK = 1.0           # fits the fit prints
TAB_RADIUS = STRIP_INSIDE_ACROSS / 2 + TAB_THICK / 2   # screw center to tab center
SLOT_CLEAR = 0.25         # slot = tab + this, each direction
# The fab mills these slots with a ~1 mm bit, so each end is rounded (r ~0.5).
# On a 1.25 mm wide slot that costs ~0.17 mm of length at the tab's square
# corners per end; lengthen the slot so the 5.15 mm tab still drops in.
ROUTER_END_ALLOW = 0.15
# The strips' printed "+" is the CLOCKWISE half of each tab seen from the
# tower side (the left half, seen from outside the tower). The v2 board had
# this backwards, which reverse-biased every strip; confirmed on the built
# board by lighting a strip from a bench supply.
PLUS_ON_CCW_SIDE = False
# Tab pads: v2's 1.6 mm pads with a 0.5 mm plated hole lost their top-to-bottom
# connection on three of six strips during soldering. Slightly deeper pads hold better,
# and a 0.8 mm hole lets solder flow through and join both sides.
PAD_DEPTH = 1.8
PAD_DRILL = 0.8
GAP = 0.5                 # between the + and - pad of one tab
SLOT_TO_PAD = 0.52        # slot edge to pad copper (the fab rule is 0.5)

# --- Housing features ------------------------------------------------------------
# Front (actuator) edge of each original button, MEASURED from the screw.
BUTTONS = {"TEST": (0.0, -39.6), "VOL+": (-10.075, -48.0), "VOL-": (10.075, -48.0)}
BOTTOM_MAX_HEIGHT = 11.0    # MEASURED: board bottom to the top of the speaker
# Tower side: the red glass necks down to ~82 mm inside diameter 13 mm above
# the board, so parts outside r = 41 mm must stay under ~12 mm (fit_stl.py
# checks this).

ORIGIN = (100.0, 100.0)     # where (0, 0) sits on the KiCad sheet


def P(x, y):
    """Top-view mm -> KiCad internal units (KiCad's Y axis points down)."""
    return pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + x), pcbnew.FromMM(ORIGIN[1] - y))


board = pcbnew.NewBoard(str(OUT))
board.GetDesignSettings().SetCopperLayerCount(2)
board.GetDesignSettings().m_CopperEdgeClearance = pcbnew.FromMM(0.3)   # typical fab minimum
nets = {}


def net(name):
    if name not in nets:
        n = pcbnew.NETINFO_ITEM(board, name)
        board.Add(n)
        nets[name] = n
    return nets[name]


def place(lib, name, ref, value, x, y, rot=0.0, bottom=True):
    """Bottom parts are flipped left-right, as if you turned the board over
    sideways: a footprint vector at angle a ends up at 180 - a - rot."""
    fp = pcbnew.FootprintLoad(str(LIB / f"{lib}.pretty"), name)
    fp.SetReference(ref)
    fp.SetValue(value)
    fp.SetPosition(P(x, y))
    fp.SetOrientationDegrees(rot)
    board.Add(fp)
    if bottom:
        fp.Flip(fp.GetPosition(), True)
    return fp


def connect(fp, pad_nets):
    for pad in fp.Pads():
        if pad.GetNumber() in pad_nets:
            pad.SetNet(net(pad_nets[pad.GetNumber()]))


def edge_line(a, b, layer=pcbnew.Edge_Cuts, width=0.1):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(P(*a))
    s.SetEnd(P(*b))
    s.SetLayer(layer)
    s.SetWidth(pcbnew.FromMM(width))
    board.Add(s)


def edge_arc(a, mid, b):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_ARC)
    s.SetArcGeometry(P(*a), P(*mid), P(*b))
    s.SetLayer(pcbnew.Edge_Cuts)
    s.SetWidth(pcbnew.FromMM(0.1))
    board.Add(s)


def text(msg, x, y, size=1.5, layer=pcbnew.F_SilkS, rot=0.0):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(msg)
    t.SetPosition(P(x, y))
    t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(size), pcbnew.FromMM(size)))
    t.SetTextThickness(pcbnew.FromMM(size * 0.15))
    t.SetTextAngleDegrees(rot)
    if layer in (pcbnew.B_SilkS, pcbnew.B_Cu):
        t.SetMirrored(True)
    board.Add(t)


# --- Outline: circle with two flats ------------------------------------------
r = DIAMETER / 2
xf = FLAT_WIDTH / 2
yf = math.sqrt(r * r - xf * xf)


edge_arc((-xf, yf), (0, r), (xf, yf))
edge_line((xf, yf), (xf, -yf))
edge_arc((xf, -yf), (0, -r), (-xf, -yf))
edge_line((-xf, -yf), (-xf, yf))

# Tower screw: plain NPTH hole.
hole = pcbnew.FootprintLoad(str(LIB / "MountingHole.pretty"), "MountingHole_3.2mm_M3")
hole.SetReference("H1")
hole.SetValue("tower screw")
hole.Value().SetVisible(False)
hole.SetPosition(P(0, 0))
for pad in hole.Pads():
    pad.SetDrillSize(pcbnew.VECTOR2I(pcbnew.FromMM(SCREW_HOLE), pcbnew.FromMM(SCREW_HOLE)))
    pad.SetSize(pcbnew.VECTOR2I(pcbnew.FromMM(SCREW_HOLE), pcbnew.FromMM(SCREW_HOLE)))
board.Add(hole)


# --- LED strip tabs: slot + two pads per strip on both copper layers -----------
def tab(i):
    deg = 60 * i
    a = math.radians(deg)
    ux, uy = math.cos(a), math.sin(a)     # radial
    tx, ty = -uy, ux                      # tangential (counter-clockwise)

    def at(rad, tan):
        return (rad * ux + tan * tx, rad * uy + tan * ty)

    # Slot outline on Edge.Cuts.
    hw = (TAB_THICK + SLOT_CLEAR) / 2
    hl = (TAB_WIDTH + SLOT_CLEAR) / 2 + ROUTER_END_ALLOW
    corners = [at(TAB_RADIUS + dr, dt) for dr, dt in ((-hw, -hl), (hw, -hl), (hw, hl), (-hw, hl))]
    for k in range(4):
        edge_line(corners[k], corners[(k + 1) % 4])

    # Pads along the outside edge of the slot, split into + and - halves.
    fp = pcbnew.FOOTPRINT(board)
    fp.SetReference(f"LED{i + 1}")
    fp.SetValue("strip tab")
    fp.Reference().SetVisible(False)
    fp.Value().SetVisible(False)
    fp.SetPosition(P(*at(TAB_RADIUS, 0)))
    board.Add(fp)
    pad_depth, gap = PAD_DEPTH, GAP
    pad_len = (TAB_WIDTH - gap) / 2
    rad = TAB_RADIUS + hw + SLOT_TO_PAD + pad_depth / 2
    plus_side = 1 if PLUS_ON_CCW_SIDE else -1
    for name, side in (("+", plus_side), ("-", -plus_side)):
        # One plated pad per half: copper on both sides, joined by its own
        # small hole, so the tab can be soldered from either side.
        pad = pcbnew.PAD(fp)
        pad.SetAttribute(pcbnew.PAD_ATTRIB_PTH)
        pad.SetShape(pcbnew.PAD_SHAPE_RECT)
        pad.SetSize(pcbnew.VECTOR2I(pcbnew.FromMM(pad_depth), pcbnew.FromMM(pad_len)))
        pad.SetDrillSize(pcbnew.VECTOR2I(pcbnew.FromMM(PAD_DRILL), pcbnew.FromMM(PAD_DRILL)))
        pad.SetNumber(name)
        pad.SetLayerSet(pad.PTHMask())
        fp.Add(pad)
        pad.SetPosition(P(*at(rad, side * (gap + pad_len) / 2)))
        pad.SetOrientationDegrees(deg)
        pad.SetLocalCoord()  # KiCad 7 saves footprint-relative positions
        pad.SetNet(net("+5V") if name == "+" else net(f"/STRIP{i + 1}-"))
    # Strip number beside its jumper, clear of the resistor pads.
    text(f"D{i + 1}", *at(TAB_RADIUS + 10.2, -2.7), size=1.1)
    text(f"D{i + 1}", *at(TAB_RADIUS + 10.2, -2.7), size=1.1, layer=pcbnew.B_SilkS)
    px, py = at(rad + 2.6, plus_side * (gap + pad_len) / 2)
    text("+", px, py, size=1.0)
    return at


for i in range(6):
    tab(i)


def track(a, b, layer, width, netname):
    t = pcbnew.PCB_TRACK(board)
    t.SetStart(P(*a))
    t.SetEnd(P(*b))
    t.SetLayer(layer)
    t.SetWidth(pcbnew.FromMM(width))
    t.SetNet(net(netname))
    board.Add(t)


def via(pos, netname, size=0.6, drill=0.3):
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(P(*pos))
    v.SetWidth(pcbnew.FromMM(size))
    v.SetDrill(pcbnew.FromMM(drill))
    v.SetNet(net(netname))
    board.Add(v)


# Pre-route the tower: a 5V ring on the bottom layer between the tab pads and
# the LED resistors, a stub out to each "+" pad, and a straight top-layer
# trace from each "-" pad to its resistor. The + and - pads alternate too
# tightly around the tower for the autorouter to finish this reliably.
_pad_outer = TAB_RADIUS + (TAB_THICK + SLOT_CLEAR) / 2 + SLOT_TO_PAD + PAD_DEPTH   # tab pads' outer edge
RING_R = _pad_outer + 1.0          # 0.8 mm ring, 0.6 mm clear of the tab pads
R_INNER = RING_R + 1.8             # LED resistor pad 1, 0.6 mm clear of the ring
_pad_rad = TAB_RADIUS + (TAB_THICK + SLOT_CLEAR) / 2 + SLOT_TO_PAD + PAD_DEPTH / 2
_pad_tan = (GAP + (TAB_WIDTH - GAP) / 2) / 2
_side = 1 if PLUS_ON_CCW_SIDE else -1
_stub = math.degrees(math.atan2(_pad_tan, _pad_rad))
stub_angles = sorted({round((60 * i + _side * _stub) % 360, 4) for i in range(6)})
# Where the hand-routed 5 V feeds (further down) join the ring: toward C2,
# toward the XIAO, and toward the amp's VIN. Each gets its own ring vertex.
FEED_C2 = 325.0
FEED_XIAO = round(math.degrees(math.acos(3.4 / RING_R)), 4)
FEED_VIN = round(360.0 - math.degrees(math.acos(-4.39 / RING_R)), 4)
ring_angles = sorted(set(stub_angles) | {float(a) for a in range(0, 360, 10)}
                     | {FEED_C2, FEED_XIAO, FEED_VIN})


def polar(rad, deg):
    return (rad * math.cos(math.radians(deg)), rad * math.sin(math.radians(deg)))


for a0, a1 in zip(ring_angles, ring_angles[1:] + ring_angles[:1]):
    track(polar(RING_R, a0), polar(RING_R, a1), pcbnew.B_Cu, 0.8, "+5V")
for i in range(6):
    deg = 60 * i
    pad_plus = polar(math.hypot(_pad_rad, _pad_tan), deg + _side * _stub)
    pad_minus = polar(math.hypot(_pad_rad, _pad_tan), deg - _side * _stub)
    on_ring = polar(RING_R, deg + _side * _stub)
    # Each "+" pad reaches the ring twice: a bottom stub, and a top stub with
    # its own via, so the connection never depends on the pad's hole alone.
    track(pad_plus, on_ring, pcbnew.B_Cu, 0.8, "+5V")
    track(pad_plus, on_ring, pcbnew.F_Cu, 0.6, "+5V")
    via(on_ring, "+5V")
    track(pad_minus, polar(R_INNER, deg), pcbnew.F_Cu, 0.6, f"/STRIP{i + 1}-")

# No tracks or vias between the slots, under the tower's plastic core
# (just outside the slots, inside the tab pads).
CORE_KEEPOUT = TAB_RADIUS + (TAB_THICK + SLOT_CLEAR) / 2 + 0.25
core = pcbnew.ZONE(board)
core.SetIsRuleArea(True)
core.SetDoNotAllowTracks(True)
core.SetDoNotAllowVias(True)
core.SetDoNotAllowCopperPour(True)
core.SetDoNotAllowPads(False)
core.SetDoNotAllowFootprints(False)
core.SetLayerSet(pcbnew.LSET(pcbnew.F_Cu).AddLayer(pcbnew.B_Cu))
outline = core.Outline()
outline.NewOutline()
for k in range(36):
    t = math.radians(10 * k)
    pt = P(CORE_KEEPOUT * math.cos(t), CORE_KEEPOUT * math.sin(t))
    outline.Append(pt.x, pt.y)
board.Add(core)


# --- XIAO ESP32-C6, tower side, USB toward the support-tab end -----------------
# Mount it on short (low-profile) female headers or solder it straight onto
# male pins; standard 8.5 mm sockets put it over the glass limit.
# Footprint in the XIAO's own top view (USB up): left column D0..D6, right
# column 5V, GND, 3V3, D10, D9, D8, D7.
XIAO_PINS_LEFT = ["D0", "D1", "D2", "D3", "D4", "D5", "D6"]
XIAO_PINS_RIGHT = ["5V", "GND", "3V3", "D10", "D9", "D8", "D7"]
XIAO_NETS = {
    "D7": "/LIGHT1", "D1": "/LIGHT2", "D6": "/LIGHT3",
    "D10": "/LIGHT4", "D4": "/LIGHT5", "D5": "/LIGHT6",
    "D8": "/I2S_BCLK", "D9": "/I2S_LRC", "D3": "/I2S_DIN",
    "D0": "/BUTTONS", "D2": "/VSENSE", "5V": "/XIAO_5V", "GND": "GND", "3V3": "+3V3",
}


def xiao(x, y, bottom=False):
    fp = pcbnew.FOOTPRINT(board)
    fp.SetReference("U1")
    fp.SetValue("XIAO ESP32-C6")
    fp.SetPosition(P(x, y))
    board.Add(fp)
    org = fp.GetPosition()

    def rel(dx, dy):
        return pcbnew.VECTOR2I(org.x + pcbnew.FromMM(dx), org.y + pcbnew.FromMM(dy))

    for col, names in ((-7.62, XIAO_PINS_LEFT), (7.62, XIAO_PINS_RIGHT)):
        for k, name in enumerate(names):
            pad = pcbnew.PAD(fp)
            pad.SetAttribute(pcbnew.PAD_ATTRIB_PTH)
            pad.SetShape(pcbnew.PAD_SHAPE_RECT if name == "D0" else pcbnew.PAD_SHAPE_CIRCLE)
            pad.SetSize(pcbnew.VECTOR2I(pcbnew.FromMM(1.7), pcbnew.FromMM(1.7)))
            pad.SetDrillSize(pcbnew.VECTOR2I(pcbnew.FromMM(1.0), pcbnew.FromMM(1.0)))
            pad.SetLayerSet(pad.PTHMask())
            pad.SetNumber(name)
            fp.Add(pad)
            pad.SetPosition(rel(col, -7.62 + 2.54 * k))
            pad.SetLocalCoord()
            if name in XIAO_NETS:
                pad.SetNet(net(XIAO_NETS[name]))
    # Body outline (21 x 17.5 mm, USB end up) on silkscreen + courtyard.
    for layer, (w, h) in ((pcbnew.F_SilkS, (17.5, 21.0)), (pcbnew.F_CrtYd, (18.0, 22.5))):
        pts = [(-w / 2, -h / 2 - 0.75), (w / 2, -h / 2 - 0.75), (w / 2, h / 2 - 0.75), (-w / 2, h / 2 - 0.75)]
        for k in range(4):
            s = pcbnew.FP_SHAPE(fp)
            s.SetShape(pcbnew.SHAPE_T_SEGMENT)
            s.SetStart(rel(*pts[k]))
            s.SetEnd(rel(*pts[(k + 1) % 4]))
            s.SetLocalCoord()
            s.SetLayer(layer)
            s.SetWidth(pcbnew.FromMM(0.12 if layer == pcbnew.F_SilkS else 0.05))
            fp.Add(s)
    t = pcbnew.FP_TEXT(fp)
    t.SetText("USB")
    t.SetLayer(pcbnew.F_SilkS)
    t.SetPosition(rel(0, -9.5))
    t.SetLocalCoord()
    fp.Add(t)
    if bottom:
        fp.Flip(fp.GetPosition(), True)
    return fp


xiao(0, 36)

# --- Schottky diode between the 5 V rail and the XIAO's 5V pin ----------------------
# That pin is wired straight to the USB port. Without the diode, a USB cable
# plugged in with the light switched off would power the whole tower and the
# charge module's output from the computer. Cathode (band) at the USB end.
cr1 = place("Diode_THT", "D_DO-41_SOD81_P10.16mm_Horizontal", "CR1", "1N5817", 12.5, 43.62,
            rot=-90, bottom=False)
connect(cr1, {"1": "/XIAO_5V", "2": "+5V"})

# --- LED driver: TBD62083APG (ULN2803A pinout) in a DIP-18 socket ----------------
u2 = place("Package_DIP", "DIP-18_W7.62mm_Socket", "U2", "TBD62083APG", 23.4, 10.16, bottom=False)
drv = {"9": "GND", "10": "+5V", "7": "GND", "8": "GND"}
for k in range(6):
    drv[str(k + 1)] = f"/LIGHT{k + 1}"
    drv[str(18 - k)] = f"/OUT{k + 1}"
connect(u2, drv)
for pad in u2.Pads():
    if pad.GetNumber() in ("7", "8", "9"):    # GND pins: solid to the pour
        pad.SetZoneConnection(pcbnew.ZONE_CONNECTION_FULL)

# --- Per-strip resistor pads, radiating from the tower --------------------------
# Each strip already carries its own 20 ohm resistor ("200"), so these are
# 0 ohm jumpers by default; the pads let you add a resistor to dim a strip.
for k in range(6):
    deg = 60 * k
    a = math.radians(deg)
    x, y = R_INNER * math.cos(a), R_INNER * math.sin(a)
    # Footprint pad 1 at origin, pad 2 at +7.62 along its X axis.
    rr = place("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
               f"R{k + 1}", "0R", x, y, rot=deg, bottom=False)
    connect(rr, {"1": f"/STRIP{k + 1}-", "2": f"/OUT{k + 1}"})

# --- Audio amp: MAX98357A breakout soldered flat on its 1x7 header -----------------
# Adafruit pin order: LRC, BCLK, DIN, GAIN, SD, GND, VIN. The module body sits
# over the board on the +Y side of the header. Solder the module directly on
# its pins (no socket) and the speaker wires to its pads (leave the screw
# terminal off) to stay under the glass.
amp = place("Connector_PinSocket_2.54mm", "PinSocket_1x07_P2.54mm_Vertical", "J3",
            "MAX98357A", -24.0, -36.0, rot=90, bottom=False)
connect(amp, {"1": "/I2S_LRC", "2": "/I2S_BCLK", "3": "/I2S_DIN", "6": "GND", "7": "+5V"})
# Module footprint (Adafruit 3006: 17.8 x 19.4 mm) for reference.
_ax, _ay = -24.0 - 1.27, -36.0 - 1.3
for a, b in (((0, 0), (17.8, 0)), ((17.8, 0), (17.8, 19.4)), ((17.8, 19.4), (0, 19.4)), ((0, 19.4), (0, 0))):
    edge_line((_ax + a[0], _ay + a[1]), (_ax + b[0], _ay + b[1]), layer=pcbnew.F_SilkS, width=0.12)
text("MAX98357A module", _ax + 8.9, _ay + 10, size=1.0)
# Pin names beside J3, to line up with the module's own labels before soldering.
for k, name in enumerate(("LRC", "BCLK", "DIN", "GAIN", "SD", "GND", "VIN")):
    text(name, -24.0 + 2.54 * k, -36.0 + 2.6, size=0.8, rot=90)

c1 = place("Capacitor_THT", "CP_Radial_D6.3mm_P2.50mm", "C1", "220uF 10V 6.3x7", 24.0, -22.0,
           rot=90, bottom=False)
connect(c1, {"1": "+5V", "2": "GND"})
c2 = place("Capacitor_THT", "C_Disc_D5.0mm_W2.5mm_P5.00mm", "C2", "100nF", 27.0, -14.0, bottom=False)
connect(c2, {"1": "+5V", "2": "GND"})

# --- Battery gauge divider: VBAT -> 100k -> VSENSE -> 100k -> GND -----------------
r7 = place("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
           "R7", "100k", -14.5, 23.0, rot=90, bottom=False)
connect(r7, {"1": "/VBAT", "2": "/VSENSE"})
r8 = place("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
           "R8", "100k", -18.5, 23.0, rot=90, bottom=False)
connect(r8, {"1": "/VSENSE", "2": "GND"})

# --- Bottom side: only low parts (speaker is 11 mm below) -------------------------
# Wires from the UPS module / cells and the optional external button solder
# straight into pads, no connector height.
j1 = place("Connector_Wire", "SolderWire-0.5sqmm_1x03_P4.6mm_D0.9mm_OD2.1mm", "J1",
           "5V GND VBAT", 24.0, -34.0, rot=0)
connect(j1, {"1": "+5V", "2": "GND", "3": "/VBAT"})
# The three original buttons share one analog pin through a resistor ladder:
# 10k pull-up to 3V3; TEST shorts to GND (0 V), VOL+ via 2.2k (~0.6 V),
# VOL- via 6.8k (~1.3 V). The firmware tells them apart by voltage.
# PTS645 angled: actuator front is 2.25 mm across and 3.15 mm ahead of pad 1.
for ref, (name, series) in zip(("SW1", "SW2", "SW3"), (("TEST", None), ("VOL+", "R11"), ("VOL-", "R12"))):
    fx, fy = BUTTONS[name]
    sw = place("Button_Switch_THT", "SW_Tactile_SPST_Angled_PTS645Vx31-2LFS", ref, name,
               fx - 2.25, fy + 3.15, rot=180)
    connect(sw, {"1": "/BUTTONS" if series is None else f"/{name}", "2": "GND"})
r10 = place("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
            "R10", "10k", -25.0, 32.0, rot=-90, bottom=False)
connect(r10, {"1": "+3V3", "2": "/BUTTONS"})
r11 = place("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
            "R11", "2k2", -31.0, -8.0, rot=-90, bottom=False)
connect(r11, {"1": "/VOL+", "2": "/BUTTONS"})
r12 = place("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
            "R12", "6k8", 11.0, -27.0, rot=0, bottom=False)
connect(r12, {"1": "/VOL-", "2": "/BUTTONS"})
j2 = place("Connector_Wire", "SolderWire-0.5sqmm_1x02_P4.6mm_D0.9mm_OD2.1mm", "J2", "EXT TEST",
           -31.0, 8.0, rot=90)
connect(j2, {"1": "/BUTTONS", "2": "GND"})

# --- 5 V distribution, routed by hand --------------------------------------------
# On v2 the autorouter ran the board's whole 5 V supply through two strip-tab
# pads. Here every 5 V connection is laid out explicitly, so the autorouter
# has nothing left to do on this net: J1 feeds C1, C2, the driver and the ring,
# the ring feeds the amp and (through CR1) the XIAO, and nothing passes through
# a tab pad.
_vin_x = polar(RING_R, FEED_VIN)[0]
track((24.0, -34.0), (24.0, -22.0), pcbnew.B_Cu, 0.8, "+5V")            # J1 5V -> C1 +
track((24.0, -22.0), (27.0, -19.0), pcbnew.F_Cu, 0.8, "+5V")            # C1 + -> C2
track((27.0, -19.0), (27.0, -14.0), pcbnew.F_Cu, 0.8, "+5V")
track((27.0, -14.0), (29.52, -11.48), pcbnew.F_Cu, 0.8, "+5V")          # C2 -> U2 pin 10
track((29.52, -11.48), (29.52, -10.16), pcbnew.F_Cu, 0.8, "+5V")
track((29.52, -10.16), (31.02, -10.16), pcbnew.F_Cu, 0.8, "+5V")
track((27.0, -14.0), (17.0, -14.0), pcbnew.B_Cu, 0.8, "+5V")            # C2 -> ring
track((17.0, -14.0), polar(RING_R, FEED_C2), pcbnew.B_Cu, 0.8, "+5V")
track((7.62, 43.62), (12.5, 43.62), pcbnew.B_Cu, 0.8, "/XIAO_5V")       # XIAO 5V -> CR1
track((12.5, 33.46), (12.5, 23.11), pcbnew.B_Cu, 0.8, "+5V")            # CR1 -> ring, clear of the antenna
track((12.5, 23.11), (4.39, 15.0), pcbnew.B_Cu, 0.8, "+5V")
track((4.39, 15.0), polar(RING_R, FEED_XIAO), pcbnew.B_Cu, 0.8, "+5V")
track(polar(RING_R, FEED_VIN), (_vin_x, -30.08), pcbnew.B_Cu, 0.8, "+5V")   # ring -> amp VIN
track((_vin_x, -30.08), (-8.76, -34.45), pcbnew.B_Cu, 0.8, "+5V")
track((-8.76, -34.45), (-8.76, -36.0), pcbnew.B_Cu, 0.8, "+5V")

# --- Silkscreen --------------------------------------------------------------------
text("REDLIGHT v3", -19, -10, size=2.0)
text("tower side", -19, -13.5, size=1.2)
text("SWITCHES ON OTHER SIDE", 3.5, -31.5, size=0.9)
text("REDLIGHT v3  speaker side", 0, 24.5, size=1.5, layer=pcbnew.B_SilkS)
text(f"max {BOTTOM_MAX_HEIGHT:g} mm parts", 0, 22, size=1.0, layer=pcbnew.B_SilkS)
text("5V  GND  VBAT", 19.4, -31.0, size=1.0, layer=pcbnew.B_SilkS)

board.Save(str(OUT))
print(f"wrote {OUT} with {len(list(board.GetFootprints()))} footprints, {len(nets)} nets")
