# Sofle Choc v1 case — design constraints

Rows marked ❓ are still open. The master design is `sofle-choc-case.sc` (SolidCraft); how it was built and why is in `PLAN.md`. The original FreeCAD build (`cad/build_case.py`) has been retired: it and its outputs are in `archive/`, which isn't in git.

## Layout

| Path | What |
|---|---|
| `sofle-choc-case.sc` | The master SolidCraft design: both halves, all parts, parameters |
| `components/` | STEP sources linked into the design (PCB, switch, keycap, encoder, knob, TRRS, battery, MCU+OLED, reset, power switch, hotswap socket), plus the switch/socket placement and occurrence maps |
| `scripts/export_both.json` | Re-exports every printable part, both halves, into `out/` |
| `scripts/steel_dxf.py` | Turns the steel plate's face DXF into the layered shop DXF |
| `out/<part>_<side>.stl` | Printable parts (tray, base, plate, minitop, plunger, slider), already laid on their print face |
| `out/<part>_<side>.step` | The same parts, plus the steel plate, in the board frame |
| `out/steel_<side>.dxf` | Optional 2 mm mild-steel bottom plate, for laser cutting |
| `kicad/`, `reference/` | Local only (not in git): the KiCad PCB and the KiCad-exported bare PCB STEP and outline DXF |

Frames: KiCad x → X, KiCad y → −Y, and Z = 0 is the PCB **top** surface. The geometry is modelled as the right half. The left half is the X-mirror, since the PCB is reversible.

## Measured (Dan, on the built board)

| Item | Value |
|---|---|
| PCB | 1.6 mm. Outline 143.37 × 111.75. Inner edge at KiCad x = 88.27 (the thumb corner sticks out to 82.1) |
| Back side | Hotswap sockets are the tallest part at **1.8 mm**. ESD SOT23-6 sits between the TRRS and the encoder. Battery connector is under the nRF module |
| Switch | Top of the black bottom housing at **+2.8**. Top of the switch at **+4.7** |
| Keycaps | Tai-Hao PBT for Choc v1. Top at **+9.0** at rest |
| Battery | **51 × 71 × 10** (rounded up) |
| Controller | SuperMini nRF52840 on the Pro Micro footprint. OLED on top of it. Power switch on the top side under the USB-C end |
| Fitted | TRRS (charging over it doesn't work), reset button between the TRRS and the controller (pressed from above), OLED, EC11 encoder |
| From photos | SuperMini sits on header strips with the OLED stacked on top (open-topped area, so height doesn't matter). The power switch is under the USB-C end of the module. The reference wall fouls it, so the USB-C notch goes 0.2 mm below the PCB top. The battery JST is on the back under the top of the module, over the floor opening. The battery lead exits at one corner |
| Holes | TH3–TH7 Ø4.1 (standoffs pass through). TH1/TH2 Ø2.2 (OLED cover) |

## Z stack (board frame)

| Z | |
|---|---|
| 1.4 → 2.8 | Plate, **1.4 mm**. Its top is flush with the top of the switch bottom housing (the clips latch under it) |
| −5.6 down | Base: a wedge. Its bottom is tilted **8°** (BASE_TILT), pivoting at the front of the battery bay (12.4 = battery 10 + 0.8 clearance + 1.6 floor there). It is 4.5 mm at the front edge and about 20.7 at the back. With the 2 mm steel, the front thumb keycaps are about **21.7 mm** off the desk (was 29) and the case front edge about 14.6 (was 22.5); the back row is about 36 |
| −1.6 → 0 | PCB |
| −3.6 → −1.6 | Socket space (1.8 mm sockets + 0.2 mm gap). The floor backs up the sockets when you type |
| −5.6 → −3.6 | Tray floor |
| up to +2.5 | Tray wall: one even height, just under the plate top, so keycaps never reach it. Matches the reference |

## Design

**Flat.** Tenting is left to a separate stand, printed later.

**ABS:** the reference parts printed in ABS fit perfectly with no shrinkage compensation, so this design copies their fits.

- **Tray** (prints floor-down, no supports). 3 mm vertical walls with a **0.6 mm** gap to the PCB, as measured on the reference case. The outer top edge has a 0.8 mm chamfer.
  - Five Ø7 bosses carry the PCB at its mounting holes. **SolidCraft design (Dec 2026):** Ø3.6 tray posts rise from the bosses through the Ø4.1 PCB holes and stop 0.1 below the PCB top. The plate's underside stays solid and sits flat on the PCB round every screw. M2 × 8 countersunk screws pass through the plate and thread down the post, boss and floor (Ø1.8 pilot, about 5.1 mm of thread). (The FreeCAD build had Ø3.4 posts on the tray and M2 × 6 screws.) Countersinks kept on TH3–TH7 (Dan: they print better). Dan's pan heads are Ø3.5 × 1.2, top at z 4.0 on a plain hole. That would still sit under the SW8/SW5/SW20/SW17 keycap edges at TH3–TH6, where pressed caps come down to about z 3.0.
  - TH1/TH2 get Ø6.5 bosses with Ø1.8 pilots for the mini top's M2 screws. Each boss is trimmed 0.3 clear of the back-side parts in the KiCad data, and 0.5 clear of every through-hole pad, since the pins and solder joints poke through the back. That leaves a flat on the D25 side of TH2 and on the TRRS-pin side of TH1. Both keep 88–92 % of the disc, and the nearest trim is 2.1–2.3 mm from the hole centre, so the wall round the pilot is at least 1.2 mm. The build log reports this. The AliExpress board's extra parts (5.1K resistors, ESD chip) aren't in the KiCad data: see Open ❓.
  - **Internal fillets:** R1.0 (`TRAY_FILLET`) where the walls, bosses and the USB-end lug meet the floor. They're cut back to the same 0.3 / 0.5 clearances, so none reaches under a socket, diode or pin. The posts (in the PCB holes) and the boss tops (under the PCB) stay sharp. The log reports how many edges OCC could fillet. The few it can't are tiny segments that stay sharp.
  - Openings: USB-C, see "USB-C opening" below. TRRS: a round Ø5.7 hole (measured Ø5.1 barrel + 0.3 clearance) on the jack axis, KiCad y 86.0 and 2.8 mm above the PCB top: measured 8.5 mm from the reset button centre (y 77.5). That is 1.4 mm closer to reset than the back-side silkscreen centre (87.4). The TH1 mini-top post is trimmed to stay 0.2 clear of the jack body; at this position the trim removes nothing. Its lower part is cut in the tray wall and its upper part in the mini-top skirt. An Ø8 counterbore from the outside, ending 1.6 mm short of the PCB edge, lets the plug housing in. The mouth (R0.6) and both edges of the step (R0.5) are rounded. The reset button is pressed from above and needs no opening. The round bump at the top-inner corner in the photos is the reference case's corner post, not a switch.
  - The floor is open under the controller for the battery lead and connector.
  - Six countersunk M3 screws hold it down into the base.
- **Plate**: matches the reference plate: 1.4 mm thick, 14.0 mm cutouts. That plate fits perfectly printed in ABS (Dan).
  - **Ribs on the underside** come down to the PCB top (about 4,260 mm² of contact), which stiffens the plate between posts. They fill everything except a 15.6 mm pocket around each switch (room for the clips), the encoder (cutout + 1 mm), a Ø4.6 clearance around each post, every pad on either side of the PCB (+0.6 mm), including the bare top-side hotswap pads of the reversible switch footprint (they reach 8.7 mm from the switch centre, past the pocket), and a zone around TH1/TH2 where there are small top-side parts. Slivers under 1.2 mm are dropped. Print it upside down using `plate_*_print.stl`. Set `PLATE_RIBS = False` for the flat plate.
  - Plate holes are now Ø2.4 M2 clearance with a 90° countersink to Ø4.0, so the screw heads sit flush with the plate top (pressed keycap bottoms are at about 3.0). The old Ø2.2 pin holes came out tight in ABS and were drilled to 2.0.
  - **Shrinkage:** the fits above (14.0 cutouts, 0.6 gap, Ø2.2 holes) were proven with *uncompensated* ABS. Once shrinkage compensation is calibrated in the slicer, everything prints true to size. Then set `SW_CUT` = 13.9 to keep the same feel.
  - The old plate sat high because it was laid on top of switches that were already fitted.
  - Assembly: pull the switches, lay the plate on the posts, screw it down (M2 × 6 countersunk, five places), then press the switches back through it into the sockets.
- **Base** (prints bottom-down, no supports). Flat, 12.4 mm thick.
  - The sides slope inward **25°** toward the desk, so it reads slimmer and the bottom footprint is about 6 mm smaller all round.
  - The battery bay sits under the controller and the first columns, **turned sideways** (71 along x, 51 along y) so it ends at y 94.6 and the tilt can pivot there. It is kept clear of the sloped walls. The tray screw at (150.3, 55.3) has no insert any more (the bay is under it); five tray screws remain.
  - A 3 mm pocket under the controller floor opening takes the battery JST and lead.
  - M3 heat-set inserts: five from the top (for the tray) and six in the underside (for the steel, drilled square to the tilted bottom; BottomInsert4 sits under the back of the bay, where the floor is 7.9 thick), kept off the battery bay. No foot recesses in the base: stick-on feet go on the flat underside, one near each corner (the top-left one is under the controller, over the battery bay).
  - The `TENT` / `TILT` parameters are still there (set to 0) if a tented base is ever wanted. The plan is a separate tenting stand instead.
- **Steel bottom plate** (optional, CNC), 2 mm mild steel, flat, on the tilted base bottom: 146.8 × 114.9 mm flat (true size, as in the DXF), about 211 g per half.
  - Same outline as the base footprint.
  - Six Ø3.4 through holes, each with a 90° countersink to Ø6.4 from the **underside**.
  - Four Ø10.5 × 0.8 feet pockets from the **underside**.
  - The DXFs are drawn **looking at the top face**. Layers: `OUTLINE`, `THRU_3.4`, `CSK_6.4_UNDERSIDE`, `POCKET_10.5x0.8_UNDERSIDE`.
  - Flip the DXF in CAM when you machine from below.

## Hardware (per half)

- 12 × M3 heat-set inserts (Ø4.0 hole, ~5.7 long)
- 6 × M3 × 8 countersunk screws (tray → base)
- 6 × M3 × 6–8 countersunk screws (steel → base; 2 mm steel + ~5 mm of thread)
- 5 × M2 × 8 countersunk screws (plate → tray bosses; SolidCraft design)
- 2 × M2 × 14 pan-head screws (mini top → tray: TH1, TH2; counterbores in the sloped front, seat ≈ 7.56, 4 mm of thread, tip ≈ 0.8 into the base) and 1 × M2 × 14 (USB-end lug). SolidCraft design; FreeCAD used 3 × M2 × 14 button heads
- 4 × Ø10 stick-on bumpons

## Open ❓

- Keycap footprint: `CAP_W` × `CAP_D` = 17.5 × 16.5. Photo estimate is about 17 × 16.5. A caliper check would be good.
- The AliExpress board has extra back-side parts near TH1/TH2 (5.1K resistors, the ESD SOT23-6 between the TRRS and the encoder) that aren't in the KiCad data. Check they clear the Ø6.5 bosses (the trims and the 2.1–2.3 mm nearest clearances are in the build log). If one doesn't, set `OLED_BOSS_D` smaller, or add its outline to the keep-outs.
- Feet: the top-inner corner sits over the battery bay, so the fourth foot lands mid-top-edge instead. Check the board doesn't rock there.
- Tenting stand: a separate design, for later.


## Mini top (controller / OLED / reset / TRRS)

- **Covers** the corner the main plate leaves open: from the tray's outer chamfer line to KiCad x 110.7 (0.3 from the main plate) and y 97, next to the encoder.
- **Heights:** slab underside 9.7 (OLED glass measured at 9.4), top 11.3. It's taller than the keycaps (9.0), so it is cut 0.4 clear of every keycap footprint, from just under the pressed keycap bottom (z 2.7) up, and 1 mm clear of the encoder knob (Ø15.7, underside 5.0 above the PCB, 4.5 pressed; measured).
- **Fixing:** two M2 × 14 button-head screws through TH1/TH2. They pass through Ø6.5 posts that stand on the pad rings, through the PCB, and into the tray's OLED bosses, giving about 2.4 mm of thread. The posts merge into the front wall and are trimmed where they would meet the main plate. A skirt rests on the tray wall top along the outer edges, with openings for USB-C (full height) and the upper part of the round TRRS hole.
- **Front wall:** 3.5 mm thick (KiCad y 93.5–97), across the full width between the skirt and the inner wall. It drops straight from the slab's front edge, knob curve included, to the PCB top, level with the post feet. It closes the cavity on the encoder side and ties the TH1/TH2 posts together. No notches for pads or the TRRS body: TH1 is 5.5 mm from the jack (measured), and nothing under the wall needs clearing. So the "minitop vs top pads" check reports about 1 mm³ where the wall and posts sit on bare D25 and TRRS pads. Set by `MT_FRONT_T`.
- **Internal fillets:** R1.0 (`MT_FILLET`) on every inside corner above the tray wall top: where the skirt, inner wall, front wall, posts and reset guide meet the slab underside, and where the posts and inner wall meet the front wall. Corners at or below z 2.5 stay sharp, so the skirt still sits flat on the tray wall. They are applied before the holes and window are cut. A filled bridge joins the TH1 post to the skirt, closing the 0.6 mm slot between them. The build log reports how many edges were filleted; any OCC can't do are left sharp and counted there.
- **OLED window:** 12 × 38 module at KiCad x 94.5–106.5, y 37.4–75.4. Window insets from the module edges are set by `OLED_WIN_INSET` = (x0, x1, USB end, pin end) = (1.2, 5.2, 9.4, 8.0). A second test fit moved the window 2 mm toward the inner edge (−x) and 2 mm toward the encoder (+y) on the right half, without changing its size. The left half is the mirror. The window flares at 45° toward the top.
- **Reset plunger:** a separate part, dropped in from below before the cover is screwed down. Ø3 head, 1 mm proud. Ø4.8 collar, held captive under a Ø6.4 guide boss. 1.2 × 2.2 foot, 0.2 above the 1.6 × 3 actuator, clear of the stakes at its ends. Print it standing on its foot (with a brim); a 45° cone joins the foot to the collar.
- **Inner wall:** a 1.4 mm wall, KiCad x 110.0–111.4, runs from the slab down to the PCB top between the controller and the keys. It was widened 0.4 mm toward the controller after a test fit showed room there. The reference block puts the module edge at 110.1, so the "minitop vs mcu" check reports a nominal 0.1 mm overlap with that rough block. The real module clears it, and the header pads are 0.5 clear. To make room, the main plate edge there is trimmed from x 111.0 back to 111.7, leaving about 2 mm of plate beside the switch cutouts. The plate strip in front of the encoder is cut away too: back to y 97.3 across the mini top's width (KiCad x 80–111.7), and back to the encoder cutout (y 98) across its width (x 92.2–107.8). The encoder cutout now opens onto the plate edge, and the front wall drops through the gap.
- **USB-end hold-down:** like the reference case's corner post. An Ø6.4 lug, blended into the outline with R2.5 fillets (the tray lug into the tray wall, the mini-top ear into the mini top's edge), sits on the tray wall 3.3 mm diagonally outside the PCB's top-inner corner (KiCad 84.97, 34.03), with a blind Ø1.8 pilot. The lug continues down through the base, leaning in with the 25° sides: it is shifted inward by the draft in both x and y, so it stays tangent to both faces. A matching ear on the mini top has an M2 clearance hole and counterbore. Use the same M2 × 14 button-head as TH1/TH2: it threads into about 7 mm of the lug.
- **Print** the mini top using `minitop_*_print.stl`, which is flipped top-face-down.

## Power switch on the back + slider

- **Switch:** MK-12C02-G015 style side-slide switch (drawing: body 6.6 × 2.7 × 1.4, lever 1.3 wide, travel 1.5). It's re-soldered in the same place on the back, so ON/OFF directions swap.
  - Measured: lever tip 1.3 past the PCB edge; lever 0.3–1.4 below the PCB (z −1.9 to −3.0).
  - Switch centre 1.6 mm toward the left edge from the USB-C centre (KiCad x 99.5, from relative measurement). The two lever positions straddle it.
- **Controller:** SuperMini 18 × 33 on the inner header rows (x 93.48 / 108.72), its edge 2 mm in from the board edge (y 38.85). The OLED is flush with the USB-C, 0.5 mm in from the board edge.
- **Slider:** a T-shaped part, 1.9 mm tall, sitting on the tray floor below the PCB.
  - A 7.0 mm inner block lives in a pocket cut 1.5 mm into the wall.
  - A fork (lever + 0.2 a side) straddles the lever tip.
  - A 3.0 mm stem pokes 1.2 mm out of the wall's outer face, with a small grip groove.
  - It's held captive by the floor, the pocket roof, the wall shoulders and the switch body. Drop it in before the PCB.
  - Print it flat.
  - Checked at both ends of its travel against the tray and the switch.

## USB-C opening

- **USB-C centre:** centred on the populated header rows (right half: the inner set at KiCad x 93.48 / 108.72, so x 101.1), blade 4.0 above the PCB top. A tape measurement from the edge gave 100.5; the headers win.
- **Opening:** a 12.6 × 7.1 stadium (plug overmould 12 × 6.5 + 0.3 all round), centred on the blade at z 4.0, so it spans z 0.45–7.55. The same shape is cut through the tray wall and the mini-top skirt.
- **Plug fit:** the plug's metal shell passes through the slot. The overmould stays outside the case: about 4.6 mm from the receptacle face to the outside of the wall.
