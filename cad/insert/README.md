# Battery insert (rev07)

`out/RedLight_Insert_rev07.stl` is the part to print; `insert.py` builds it
from the original SolidWorks insert (`RedLight_Insert_rev04.step`). It is
91 mm across and 78 mm tall, about 80 cm³ of plastic if printed solid.

## Printing

| Setting | Recommendation |
|---|---|
| Material | **PETG**. ASA or ABS also work. Avoid PLA: it softens around 55–60 °C, and the cells and charge module run warm. Avoid carbon-fibre or other conductive filaments next to the battery contacts |
| Orientation | **Flange down** on the bed, battery tube pointing up |
| Layer height | 0.2 mm |
| Walls | 4 perimeters, so the tube and bay walls print solid |
| Top / bottom | 5 layers |
| Infill | 20–25 % gyroid (only the flange and thick sections have any) |
| Supports | **Needed.** Tree/organic supports at a 50° threshold, or paint them on (see below) |
| Bed adhesion | None needed; the flange is a 91 mm disc. Turn on elephant-foot compensation (about 0.15 mm), because the flange face is a fit surface |
| PETG temperatures | Nozzle 235–245 °C, bed 75–85 °C, part fan 30–50 % |

Faces that overhang when printed flange-down, measured from the model:

* the **door recess** in the flange face, a 1.9 mm deep pocket that prints as a
  ceiling just above the bed;
* the flange-facing sides of the **ears and half-round bumps**, at about 7 mm,
  13 mm and 57 mm above the bed. These are fit surfaces and must come out flat,
  so support them properly;
* small ledges near the deep end, at about 77 mm.

The charge-module rails have 45° tapers and print without support.

## Fitting the charge module

The rails in the side bay were drawn for a bare 30 × 35 mm board held by its
two long edges. The real DFR0446 has its battery socket overhanging one long
edge and its USB sockets right beside both, so it cannot go in the slots.

`module_carrier.py` builds a small carrier that does fit the existing rails:

* a tongue slides into the rail slots, up to their stop;
* a deck sits above the rails and the module mounts on it, clear of them;
* a printed 2 mm pin goes through the module's mounting hole (2.4 mm, too
  small for an M3 screw) and fixes its position;
* an M3 × 6 screw beside the board's top edge clamps that corner down with
  its head;
* a lip holds the board's free edge beside the battery socket, and a stop sits
  between the two USB sockets;
* the deck is open under the big USB socket, so wires can be soldered to the
  back of the board there. Solder to the BAT pads; a plug in the battery socket
  would hit the bay wall.

To fit the module: tilt it, slide its battery-socket edge under the lip, lower
the other side so the hole drops over the pin, and drive the screw. Then slide
the carrier into the rails from the deep end.

It prints standing on its collar end (the end with the screw boss), no
supports. The script loads the rev07 model and checks that neither the carrier
nor the module's bulk intersects it; `out/module_carrier.png` shows the fit.

The module dimensions at the top of the script were all measured on the board.
The board stands 2.3 mm off the deck to clear its tallest solder point, which
leaves 1.2 mm between the big USB socket and the battery tube wall. Not yet
printed or tried.

## Fuse cradle (three cells and the fuse)

The battery tube is 41.5 × 42.5 mm inside. Two 2-cell holders back to back
measure 40.1 × 32.5 mm empty, but the cells stand proud of the holders' open
faces, so with cells in the pack fills the tube and the inline fuse holder
(10.25 mm across, 45.8 mm long) does not fit beside it.

`fuse_cradle.py` builds a dummy cell for the fourth bay. The fuse holder snaps
into its channel and sits below the level of the cell tops, so the pack, fuse
and leads slide out through the door as one block. The leads leave through the
open pockets at each end of the cradle, run in the valley beside the
neighbouring cell and cross the holder's end wall between the contact tabs.
With the pack's minus end at the door, the fused + lead and the minus lead
both end there.

It prints flat side down, channel up, no supports. Assumed, not measured:
20 mm between bay centres, and that the fuse holder is fattest near its
middle. Not yet printed or tried.
