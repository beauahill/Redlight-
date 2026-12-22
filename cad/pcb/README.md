# Replacement tower PCB (v3)

Drop-in replacement for the original "Red Light 2.0" board: same outline
(109.5 mm circle, 74.15 mm across the flats), a 4.2 mm tower screw hole, and
six slots for the 5.15 mm LED strip tabs.

The speaker sits only 11 mm below the board, so all tall parts go on the
**tower side**, which is hidden inside the housing. On that side the red glass
necks down to ~82 mm inside diameter 13 mm above the board, so anything
outside r = 41 mm is kept under 12 mm (`fit_stl.py` checks this). The tallest
part is the XIAO at ~9.5 mm. The speaker side carries
only the angled TEST switch (~4 mm) and solder pads for wires.

![preview](out/pcb_preview.png)

## Revisions

**v3 (current files, not yet fabricated).** `redlight.kicad_pcb` and
`redlight-gerbers.zip` are v3. Changes from v2:

* **Strip polarity fixed.** +5V is on the clockwise half of each tab seen from
  the tower side (the left half, seen from outside the tower), where the strips'
  printed "+" is. The board's printed "+" marks it.
* **5 V no longer runs through a tab pad.** Every 5 V connection is laid out by
  hand in `make_pcb.py`: the tower's ring is fed from the XIAO and from
  J1/C1/C2 by its own tracks.
* **Sturdier tab pads.** 1.8 mm deep with a 0.8 mm plated hole (was 1.6 / 0.5),
  and each "+" pad reaches the ring on both layers through a second via.
* **USB can't back-feed the light.** A Schottky diode (CR1) feeds the XIAO's 5V
  pin from the 5 V rail. That pin is wired straight to the USB port, so on v2 a
  cable plugged in with the light switched off powers the whole tower and the
  charge module's output from the computer.
* Strip numbers D1–D6 are printed beside their jumpers, and the tower side says
  "SWITCHES ON OTHER SIDE".

Checked: KiCad DRC reports 0 unconnected and 0 errors, and a separate script
check confirms the polarity, that every net is joined by copper, and that the
5 V net stays connected with the six tab pads ignored. The firmware pin map is
unchanged. The BOM, the assembly drawings and the fit model below are for v3; for
a v2 board, leave out CR1.

SW1 (TEST) has not moved: on the built light its plunger ended up short of the
button, but whether the switch should move, and which way, is only settled once
the extender or the longer plunger has been tried (see `docs/PLAN.md`).

**v2 (the board that was built).** Kept in `v2/redlight_v2.kicad_pcb`. Two faults:

* **The strip-tab pads are swapped.** +5V is on the counter-clockwise half, so
  strips soldered in as-is are reverse-biased and never light. Turning the
  strips end for end does not help: the top "+" pad is the same point as the
  bottom "+", but the pad beside it is not a return path.
* **The 5 V feed runs through strip D2's tab pad**, whose small plated hole made
  a high-resistance joint (5 V at the XIAO, 1.8–4.7 V at J1).

A built v2 board is fixed by the rework drawn by `rework.py`: three trace cuts
make the tower's common pads ground, a wire feeds 5 V straight from the XIAO to
J1, and a TBD62783APG source driver with pins 9 and 10 crossed over replaces the
TBD62083APG. Firmware is unchanged. On the first build, strips D1, D2 and D5
also needed a wire from their "−" half to a neighbour's.

![rework, tower side](out/rework_tower_side.png)

![rework, speaker side](out/rework_speaker_side.png)

![rework, driver chip](out/rework_chip.png)

## Assembly drawings

Where every part goes, with orientation notes and a soldering order:

![tower side](out/assembly_tower_side.png)

![speaker side](out/assembly_speaker_side.png)

## Files

| File | What |
|---|---|
| `redlight-gerbers.zip` | upload this to JLCPCB / PCBWay / OSH Park |
| `redlight.kicad_pcb` | KiCad board (opens in KiCad 7, 8, 9) |
| `out/redlight_fit.stl` | printable fit model (tower-side parts as blocks of real size/height) |
| `make_pcb.py` | generates the board: outline, slots, placement, nets |
| `route.py` | autoroutes (Freerouting), pours ground, DRC, Gerbers |
| `fit_stl.py` | builds the fit model from the board |
| `assembly.py` | draws the assembly drawings from the board file (no KiCad needed) |
| `rework.py` | draws the rework for built v2 boards (see Revisions) |
| `v2/redlight_v2.kicad_pcb` | the v2 board as fabricated, for reference |

There's no schematic sheet. The netlist is defined in `make_pcb.py`, and
`docs/WIRING.md` has the circuit.

## Ordering

JLCPCB settings that were checked for this board: FR-4, 2 layers, 1.6 mm,
1 oz, HASL, tented vias, 0.3 mm min via, ±0.2 mm outline tolerance, single
PCB, no assembly. Color is free choice. The six tab slots are 5.7 × 1.25 mm;
the extra length covers the router's rounded slot ends.

2 layers, 1.6 mm, any color, HASL (lead-free is fine), 1 oz copper.
The six tab slots and the screw hole are cut from the Edge.Cuts outline
(non-plated), which every fab handles at no extra cost. Leave other options
at their defaults.

## Parts (BOM)

| Ref | Part | Notes |
|---|---|---|
| U1 | Seeed XIAO ESP32-C6 | on 2× 1x7 **low-profile** female headers (≤ 5 mm), or soldered straight onto male pins. Standard 8.5 mm sockets are too tall for the glass |
| U2 | TBD62083APG | DIP-18, in a DIP-18 socket. ULN2803A also fits (dimmer) |
| R1–R6 | wire jumpers (0 Ω) | each strip has its own 20 Ω resistor ("200"). Use a clipped lead; the pads take a 1/4 W axial resistor if you ever want to dim a strip |
| R7, R8 | 100 kΩ 1/4 W axial | battery gauge divider |
| C1 | 220 µF 10 V electrolytic, 6.3 mm dia, 2.5 mm pitch, up to 6.3 × 11 mm | e.g. Rubycon 10YXS220MEFC6.3X11 (Digi-Key 1189-10YXS220MEFC6.3X11-ND). Sits inside the glass neck, so 12.5 mm tall is fine. Watch polarity |
| CR1 | 1N5817 Schottky diode, DO-41 | v3 only. Band toward the XIAO's USB end |
| C2 | 100 nF (0.1 µF) ceramic, 50 V, 5.08 mm pitch | e.g. KEMET C322C104K5R5TA. The C320C104K5R5TA (Digi-Key 399-4264-ND) also works with its 2.54 mm leads spread slightly |
| J1 | solder pads, 3-way (speaker side) | 5V / GND / VBAT wires from the UPS module + cells |
| J2 | solder pads, 2-way (speaker side) | optional external TEST button |
| J3 | (holes only) | MAX98357A breakout soldered straight on its 1x7 male header, components facing away |
| SW1–SW3 | PTS645 right-angle 6 mm tact switch (speaker side) | TEST, VOL+, VOL- at the housing's buttons |
| R10, R11, R12 | 10 kΩ, 2.2 kΩ, 6.8 kΩ 1/4 W axial | button resistor ladder |
| — | MAX98357A breakout (Adafruit 3006 or clone) | **leave the screw terminal off**; solder the speaker wires to its + / − pads |

## Final check (before ordering)

* Netlist dumped from the board and compared against the firmware pin map
  (`src/config.h`): every XIAO pin, lights 1-6 in order around the tower,
  I2S, button ladder, battery sense.
* XIAO ESP32-C6 D-pin to GPIO mapping and TBD62083APG pinout (pin 9 GND,
  pin 10 COMMON) confirmed against published pinouts / the Toshiba datasheet.
* DRC: no copper errors, no unconnected pads. Fit prints checked in the housing.
* Not verifiable here: the MAX98357A module's orientation on J3. J3 has the
  pin names printed beside it; line them up with the module's labels before
  soldering (mount it upside down if that's what makes them match).

## Before ordering

- [x] Flat fit print: outline, tab slots, screw hole
- [x] Fit print v3 (no support tab): outline, slots, screw hole, parts clearance
- [ ] v2 fit print: tower-side parts clear the dome, tab sits in the recess
- [x] Tab thickness 1.0 mm, width 5.15 mm; strip inside faces 13.6 mm across (slot centers at r = 7.3 mm)
- [x] "+" is the **clockwise** half of each tab from the tower side (v2 had this backwards; confirmed by lighting a strip from a bench supply)
- [x] Button positions (TEST 39.6 mm, VOL± 48 mm and 20.15 mm apart)
- [x] Strips run on 5 V (very bright on the bench supply); worst case ~160 mA each

To regenerate after a change:

```bash
python3 cad/pcb/make_pcb.py
FREEROUTING_JAR=~/freerouting-1.9.0.jar python3 cad/pcb/route.py   # needs Java (+ xvfb-run on headless Linux)
python3 cad/pcb/fit_stl.py
```
