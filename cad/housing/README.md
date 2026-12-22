# Printed housing for the replicas

Everything around the tower PCB for the four new lights: two shell halves
with the guard cage built in, the red globe, the speaker cup and the button
plungers. `housing.py` builds them all; `fit_check.py` puts the whole light
together (PCB, tower, strips, battery insert, speaker) and checks that nothing
runs into anything, that the front half can slide on, and the spots that are easy
to get wrong (screw depth, wall thickness, sound slots, USB plug, button travel).

![front](out/render_outside.png) ![back](out/render_back.png) ![section](out/render_section.png)

It follows the original's size and shape (300 mm tall, 134 mm foot, 97 mm
neck, 114 mm collar band, 111 mm cage, all MEASURED), with our own details:
no emblem plate, a bow-tie button on the front (VOL+ / TEST / VOL−), printed
lugs on the seam for M3 screws, a ring of slots under the collar that lets the
horn out, and two openings in the back: the barrel jack, and the XIAO's USB port.

## Parts per light

| File | Print | Notes |
|---|---|---|
| `out/housing_front.stl` | 1 | front half (buttons) |
| `out/housing_back.stl` | 1 | back half (barrel jack, heat-set inserts) |
| `out/globe.stl` | 1 | translucent red PETG |
| `out/speaker_cup.stl` | 1 | holds the 64 mm speaker face up |
| `out/button_vol_plus.stl`, `button_vol_minus.stl` | 1 each | |
| `out/button_test.stl` **or** `button_test_long.stl` | 1 | see "Which TEST button" |
| `out/usb_cover.stl` | 1 | press-in cover for the USB opening; optional, stops red light leaking out |
| `../tower/out/tower_core.stl` | 1 | |
| `../insert/out/RedLight_Insert_rev07.stl` | 1 | battery insert, unchanged |

Hardware per light: 10 × **M3 × 8 mm** socket-head screws (longer ones hit the
bottom of the hole before they clamp), 10 × M3 heat-set inserts (4.2 mm hole,
≤ 5 mm long), four 10 mm stick-on rubber feet, a panel-mount 5.5 × 2.1 mm barrel jack with an M8
thread, and a 4 Ω 3 W, 64 mm speaker.

### Which TEST button

On the v2 board that was built, the TEST switch's plunger sat about 1.5 mm
further from the front than drawn. Before closing the first light, lay the front
half over a board with its switches fitted and try `button_test.stl`. If pressing
it all the way doesn't click the switch, use `button_test_long.stl`, which reaches
1.5 mm further. If the long one holds the switch down by itself, go back to the
short one.

## Printing (Bambu H2S)

**Halves**: grey or silver PETG, **standing upright** on the foot (300 mm
tall, which fits the H2S's 340 mm). Upright, the outside is smooth and the
grooves and lugs print without support.
* Tree supports, for the cage rings, the arcs at the top and the ledge of the
  bottom plate over the insert recess. Paint them there only. The PCB and globe
  grooves, the tops of the sound slots and the USB opening are short overhangs or
  bridges that print without; keep supports out of the grooves, where they are
  hard to pick clean.
* 4 walls, 15 % gyroid, 0.2 mm layers. Slow the outer wall above the collar:
  the cage bars are 3.65 mm and 165 mm tall. A brim helps keep the half from
  rocking.

**Globe**: translucent red PETG, **flange down**. The skirt, the 45° taper and
the ribbed cylinder print without support. The rounded top flattens out near
the apex, so paint supports onto just the inside of the top 10 mm or so.
Vase mode won't work (the flange and ribs need more than one wall). A matte
or textured plate makes the flange face frosted, which doesn't matter.

**Speaker cup**: rim down, no support. **Buttons**: on their side, no support.
**USB cover**: standing on its flat edge, no support.
**Tower core**: flange down (see `cad/tower/README.md`).

## Assembly

1. Press the 10 heat-set inserts into the back half's lugs.
2. Glue the speaker into the cup's top recess, face up, wires out through the
   notch. Fit the barrel jack in the back half. Stick the rubber feet into the
   four round recesses underneath.
3. Drop the button plungers into the front half's bow-tie from the inside,
   stop plates against the wall.
4. Lay the back half on its back, open side up. Set in, from the bottom up:
   * the battery insert, flange in the recess, ears above the bottom plate. **It has
     to go in now:** the ears are 4.6 mm wider than the opening on each side,
     so it can't be pushed in afterwards. The cells still come out through its door;
   * the speaker cup, rim in the lower groove, wire notch toward the back;
   * the tower PCB in its groove, XIAO toward the back, switches toward the front.
     The groove ends at the board's flats, which stops it from turning;
   * the globe, flange in the groove just above, its notch over the USB opening.
5. Lower the front half on. Two pins at the foot and two on the collar line the
   halves up. Screw them together, a little at a time.
6. Press the cover into the USB opening. It pries out with a fingernail or a small
   screwdriver when you need the port (read the USB warning in
   [docs/WIRING.md](../../docs/WIRING.md) first).

**Volume button direction:** the board puts VOL+ on the left as you face
the front. If you'd rather have + on the right, swap the two in the firmware's
button handling rather than moving parts.

## What's measured and what's assumed

* MEASURED: overall height, foot, neck, collar, cage diameters, foot height,
  PCB groove at 112 mm, 37 mm from the speaker groove to the PCB groove, cup
  rim 91.5 mm, cup 22.8 mm tall, 64 mm speaker, globe 170 mm tall, 86 mm
  cylinder, 109 × 2.1 mm flange, 100 mm inside above the flange for 17.4 mm,
  cage bars 3.65 mm, rings 40 mm apart, wall 2.1 mm.
* Our own: the sound slots (44 slots, 3 × 13 mm). The original speaker fires down
  through the open bottom, where the replica has its battery insert, so this one
  faces up and the sound leaves through the slots just above the cup.
* Changed on purpose: the speaker groove is at 80 mm (the original's is at
  75 mm) so the battery insert's top clears the cup. The wall is 2.4 mm, for
  six perimeters.
* Assumed: the globe's rounded top is 28 mm tall, its wall is 2 mm, 120 ribs.
  The switch actuators are 3.5 mm under the board. `fit_check.py` passes with
  these.

**Nothing here has been printed yet.** Print one set and build one light before
printing the other three.
