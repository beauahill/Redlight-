"""Check that the whole light goes together.

    python3 cad/housing/fit_check.py

Puts every part where it goes (housing halves, globe, speaker cup and a
stand-in speaker, button plungers, the tower PCB fit model with stand-ins for
its underside switches, tower core, strips, battery insert and sled) and checks:

  * no two parts overlap;
  * the front half and its buttons can slide on from the front without hitting
    anything on the way (some parts are captured between the halves);
  * the spots that are easy to get wrong: walls around the screw heads, screw and
    insert depth, thread in the tower core, material between the button holes and
    the PCB groove, room for the horn's sound, the USB plug, button travel.

Exits non-zero if any of it fails, or if a check could not be carried out.
Takes about 40 s on four cores.
"""
import itertools
import math
import multiprocessing as mp
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "cad/housing"))
sys.path.insert(0, str(ROOT / "cad/tower"))

import cadquery as cq
import core as C
import housing as H

BOARD_Z = H.PCB_Z - H.PCB_T / 2 - 0.15      # the board rests on the bottom of its groove
BOARD_TOP = BOARD_Z + H.PCB_T
CUP_TOP = H.PLACE["speaker_cup"][2] + H.SPK_CUP_H

# How far the front half is pulled off while checking its way in (mm).
SLIDE = (0.5, 2.0, 4.0, 8.0, 15.0, 30.0, 50.0)
# These move with the front half.
FRONT = ("front", "button_test", "button_vol_plus", "button_vol_minus")
# Meant to be tight: the ridges on the USB cover's sides (mm3).
PRESS_FIT = {("back", "usb_cover"): 1.0}


def place_parts():
    parts = H.build()
    p = {"front": parts["housing_front"], "back": parts["housing_back"]}
    for name, at in (("globe", "globe"), ("cup", "speaker_cup")):
        p[name] = parts[at].translate(H.PLACE[at])
    for b in ("button_test", "button_vol_plus", "button_vol_minus", "button_test_long", "usb_cover"):
        p[b] = parts[b]
    p["pcb"] = cq.importers.importStep(str(ROOT / "cad/pcb/out/redlight_fit.step")).translate((0, 0, BOARD_Z))
    p["core"] = C.build().translate((0, 0, BOARD_TOP))

    strips = None
    x = C.AF_OUT / 2 + 0.5
    for k in range(6):
        s = (cq.Workplane("XY").workplane(offset=-3.4).center(x, 0).rect(1.0, 5.15).extrude(3.4)
             .union(cq.Workplane("XY").center(x, 0).rect(1.0, 6.15).extrude(C.BODY))
             .union(cq.Workplane("XY").workplane(offset=C.BODY).center(x, 0).rect(1.0, 5.15).extrude(2.9))
             .rotate((0, 0, 0), (0, 0, 1), 60 * k).translate((0, 0, BOARD_TOP)))
        strips = s if strips is None else strips.union(s)
    p["strips"] = strips

    p["insert"] = H.insert_in_place()
    # The battery sled's far end (cad/insert/battery_adapter.py): a frame with its
    # corners cut off, centered 12 mm off the insert's axis, 1 mm past its end.
    u, v, cut = 20.55, 21.05, 34.58
    pts = [(u, cut - u), (cut - v, v), (v - cut, v), (-u, cut - u), (-u, u - cut), (v - cut, -v), (cut - v, -v), (u, u - cut)]
    p["sled"] = (cq.Workplane("XY").workplane(offset=H.INSERT_FLANGE_T + 72.7).center(12.0, 0)
                 .polyline(pts).close().extrude(1.3))
    # 64 mm speaker on the cup, its 40 mm magnet hanging 20 mm down.
    p["speaker"] = (cq.Workplane("XY").workplane(offset=CUP_TOP - 1.5).circle(H.SPEAKER_D / 2).extrude(4)
                    .union(cq.Workplane("XY").workplane(offset=CUP_TOP - 20).circle(20).extrude(18.5)))
    # The angled switches under the board, actuators included.
    sw = None
    for x, y in H.SWITCHES.values():
        b = H.box(x - 3.5, x + 3.5, y, y + 9.65, BOARD_Z - 7.0, BOARD_Z)
        sw = b if sw is None else sw.union(b)
    p["switches"] = sw
    # Barrel jack: 11 mm body reaching 16 mm in from the neck's inside.
    y = H.NECK_R - H.WALL
    p["jack"] = cq.Workplane("XZ").workplane(offset=-(y - 16)).center(0, H.JACK_Z).circle(5.5).extrude(-16.0 + 0.8)
    # USB plug in the port, at its lowest and highest.
    plug = None
    for z in (5.4, 7.9):
        b = H.box(-6.25, 6.25, 48.4, 80, BOARD_TOP + z - 3.5, BOARD_TOP + z + 3.5)
        plug = b if plug is None else plug.union(b)
    p["usb_plug"] = plug
    return p


P, BOX = {}, {}


def load(folder):
    """Reads the parts back in; each worker process starts with this."""
    for f in sorted(Path(folder).glob("*.brep")):
        shape = cq.Shape.importBrep(str(f))
        P[f.stem] = cq.Workplane().add(shape)
        BOX[f.stem] = shape.BoundingBox()


def boxes_apart(a, b, dy=0.0):
    return (a.xmax < b.xmin or b.xmax < a.xmin or a.ymax + dy < b.ymin or b.ymax < a.ymin + dy
            or a.zmax < b.zmin or b.zmax < a.zmin)


def overlap(job):
    """Volume two parts share, with the first moved by dy; a string if it can't be worked out."""
    a, b, dy = job
    try:
        if boxes_apart(BOX[a], BOX[b], dy):
            return job, 0.0
        first = P[a].translate((0, dy, 0)) if dy else P[a]
        common = first.intersect(P[b])
        return job, sum(s.Volume() for s in common.solids().vals())
    except Exception as e:          # a check that did not run is not a pass
        return job, f"{type(e).__name__}: {e}"


def filled(part, probe):
    """How much of `probe` is inside the part, 0 to 1."""
    common = P[part].intersect(probe)
    return sum(s.Volume() for s in common.solids().vals()) / sum(s.Volume() for s in probe.solids().vals())


def tube(x, z, r0, r1, y0, y1):
    """A pipe-shaped probe lying along Y."""
    return cq.Workplane("XZ").workplane(offset=-y0).center(x, z).circle(r1).circle(r0).extrude(-(y1 - y0))


def spots(part):
    """The checks of single spots, as (what, ok, detail)."""
    out = []
    lugs = [(s * (H.lug_r(z) + H.LUG_HOLE), z) for z in H.LUG_Z for s in (-1, 1)]
    if part == "front":
        r = H.HEAD_D / 2
        worst = min(filled("front", tube(x, z, r + 0.02, r + 1.5, -5.9, -3.1)) for x, z in lugs)
        out.append(("1.5 mm of wall all around every screw head", worst > 0.995, f"{worst:.1%} there"))
        worst = min(filled("front", tube(x, z, H.SCREW_D / 2 + 0.02, r, -2.95, -0.05)) for x, z in lugs)
        out.append(("solid seat under every screw head", worst > 0.995, f"{worst:.1%} there"))
        web = (H.PCB_Z - H.PCB_T / 2 - 0.15) - (H.CAP_Z + H.CAP_R + H.BTN_CLEAR)
        f = 0.0
        if web > 0.1:
            probe = H.box(-14, 14, -55.0, -53.0, H.CAP_Z + H.CAP_R + H.BTN_CLEAR + 0.05, H.PCB_Z - H.PCB_T / 2 - 0.2)
            f = filled("front", probe.intersect(H.ring(H.COLLAR_IN_R + 0.1, H.PCB_R, 0, 200)))
        out.append(("solid web between the button holes and the PCB groove", web >= 0.8 and f > 0.995, f"{web:.2f} mm, {f:.1%} there"))
    if part == "back":
        worst = min(filled("back", tube(x, z, H.INSERT_D / 2 + 0.02, H.INSERT_D / 2 + 1.4, 0.05, 5.4)) for x, z in lugs)
        out.append(("1.4 mm of wall all around every threaded insert", worst > 0.995, f"{worst:.1%} there"))
        reach = 8.0 - H.HEAD_DEPTH
        out.append(("an M3 x 8 screw gets 4 mm or more into the insert and doesn't bottom out",
                    4.0 <= reach <= H.INSERT_DEPTH, f"{reach:.1f} mm in a {H.INSERT_DEPTH:.1f} mm hole"))
    if part == "front" or part == "back":
        # How much of a thin band in the neck wall, level with the slots, is open.
        r, z0, z1 = H.NECK_R - 1.2, H.SLOT_Z[0], 95.0
        half = H.box(-100, 100, *((-100, 0) if part == "front" else (0, 100)), 0, 200)
        band = H.ring(r, r + 0.2, z0, z1).intersect(half)
        area = (1 - filled(part, band)) * math.pi * r * (z1 - z0)
        need = 0.15 * math.pi * (H.SPEAKER_D / 2) ** 2
        out.append((f"sound slots in the {part} half open 15 % of the speaker's area or more", area >= need,
                    f"{area:.0f} mm2, needs {need:.0f}"))
    if part == "core":
        probe = cq.Workplane("XY").workplane(offset=BOARD_TOP + 0.1).circle(3.2).circle(C.PILOT / 2 + 0.02).extrude(C.BOSS_LEN - 0.2)
        f = filled("core", probe)
        out.append((f"{C.BOSS_LEN:.0f} mm of solid plastic around the core's screw", f > 0.995, f"{f:.1%} there"))
    return out


def gap(job):
    a, b, low, high, why = job
    d = P[a].val().distance(P[b].val())
    return f"{why}: {a} to {b}", low <= d <= high, f"{d:.2f} mm (wants {low} to {high})"


GAPS = [
    ("insert", "cup", 0.4, 99, "room above the battery insert"),
    ("sled", "cup", 0.4, 99, "room above the battery sled"),
    ("insert", "jack", 2.0, 99, "room for the jack's wires"),
    ("speaker", "switches", 0.2, 99, "room above the speaker"),
    ("globe", "strips", 5, 99, "globe clear of the LEDs"),
    ("globe", "front", 0.05, 0.5, "globe held, not pinched"),
    ("cup", "front", 0.05, 0.5, "speaker cup held, not pinched"),
    ("button_test", "switches", 0.1, 0.4, "button reaches its switch"),
    ("button_vol_plus", "switches", 0.1, 0.4, "button reaches its switch"),
    ("button_vol_minus", "switches", 0.1, 0.4, "button reaches its switch"),
]


def run(job):
    kind, arg = job
    try:
        if kind == "overlap":
            return kind, overlap(arg)
        return kind, spots(arg) if kind == "spots" else [gap(arg)]
    except Exception as e:
        return "spots", [(f"{kind} {arg}", False, f"could not check: {type(e).__name__}: {e}")]


def main():
    parts = place_parts()
    # Not in the light at the same time, or drawn as going into each other.
    never = [{"button_test", "button_test_long"}, {"button_test_long", "switches"}, {"usb_plug", "usb_cover"},
             {"insert", "sled"}, {"jack", "back"}]
    jobs = [("overlap", (a, b, 0.0)) for a, b in itertools.combinations(parts, 2) if {a, b} not in never]
    rest = [n for n in parts if n not in FRONT and n not in ("button_test_long", "usb_plug")]
    jobs += [("overlap", (a, b, -d)) for a in FRONT for b in rest for d in SLIDE]
    jobs = [("spots", n) for n in ("front", "back", "core")] + [("gap", g) for g in GAPS] + jobs

    bad, checks, pairs = 0, [], 0
    with tempfile.TemporaryDirectory() as folder:
        for name, part in parts.items():
            shape = part.val() if len(part.vals()) == 1 else cq.Compound.makeCompound(part.vals())
            shape.exportBrep(str(Path(folder) / f"{name}.brep"))
        # Fresh processes: the CAD kernel's threads hang in copies of a running one.
        with mp.get_context("spawn").Pool(initializer=load, initargs=(folder,)) as pool:
            results = pool.imap_unordered(run, jobs)
            for _ in jobs:
                kind, result = results.next(timeout=240)
                if kind != "overlap":
                    checks += result
                    continue
                pairs += 1
                (a, b, dy), volume = result
                where = f" with the front half {-dy:g} mm out" if dy else ""
                if isinstance(volume, str):
                    print(f"FAIL  {a} and {b}{where}: could not compare them ({volume})")
                    bad += 1
                elif volume > PRESS_FIT.get((a, b), 0.01):
                    print(f"FAIL  {a} and {b} overlap{where}: {volume:.2f} mm3")
                    bad += 1
    print(f"{len(parts)} parts, {pairs} comparisons, {bad} overlaps or errors")
    for what, ok, detail in sorted(checks):
        print(f"{'ok  ' if ok else 'FAIL'}  {what}: {detail}")
        bad += not ok
    print("everything fits" if not bad else f"{bad} PROBLEMS")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
