# Sofle case in SolidCraft: plan and decisions

This redoes the case from `cad/build_case.py` (FreeCAD) interactively in SolidCraft. It covers the **right half only**. The left half is a mirror export at the end. Design facts, fits and the Z stack are in `CONSTRAINTS.md`.

> **Files (21 Dec 2026):** the folder was flattened and `case_right.sc` renamed `sofle-choc-case.sc`: `sofle-choc-case.sc`, `components/` and `scripts/` now sit at the top of `sofle-case/`, and exports go to `out/`. Only `scripts/export_both.json` and `scripts/steel_dxf.py` are kept. The one-off build scripts named below, the FreeCAD `cad/` and its `out/` (the `ref_*` files), and the stage screenshots are in `archive/`, which isn't in git.

## Setup

- SolidCraft is the flatpak `io.tangencylabs.solidcraft`. Its CLI is `flatpak run --command=solidcraft-cli io.tangencylabs.solidcraft`.
- The flatpak is allowed to read and write this `sofle-case` folder.
- The MCP bridge to the open app is `solidcraft-live` in the Claude Code user config. It runs `solidcraft-cli mcp --connect 127.0.0.1:27878`. In the app, turn on Preferences › Assistant › Agents through MCP › "Let AI agents connect".
- The agent guides come from `solidcraft-cli skill solidcraft-modeling` (and `-checking`, `-editing`, `-mechanisms`).

## Structure (Dan's call)

- **Components are separate STEP files**, one per real part, in `components/`. That way a fix to one part, such as the hotswap socket, flows through the whole model with Update Links (`component.update_links`).
  - `hotswap_socket.step`: Dan models it once. It is drawn in the footprint frame: switch centre at the origin, as KiCad draws the footprint at rotation 0 seen from the top, with Z = 0 at the PCB top. It is placed 29 times from the `Choc_Hotswap_SK6812MiniE` positions and rotations in KiCad. KiCad y becomes −Y.
  - `pcb.step`: exported from KiCad with `kicad-cli` once Dan has cleaned up the board. That cleanup adds the SOT-23-6 ESD chip and the 5.1K resistors, and deletes the parts that aren't fitted. After the export, regenerate the outline and keep-outs from the board.
  - The others are switch, keycap, encoder and knob, TRRS, battery, MCU+OLED, reset and power switch. Start from `../out/ref_*.step` where they are good enough.
- **The case is one assembly/hybrid design**, `sofle-choc-case.sc`, with optional `.json` saves for git diffs. It holds the tray, plate, mini top, plunger, slider and base as bodies or components. The components above are linked in as references, which are not printed.
- **Frame:** KiCad x → X, KiCad y → −Y, Z = 0 at the PCB top. This is the same frame as `cad/` and `out/ref_*`.

## Stages

1. Reference layer: the linked components and parameters for the Z stack, walls and gaps.
2. Tray: the walls, posts and bosses first, then the openings (USB-C, TRRS, slider).
3. Plate: the cutouts first, then the ribs. The goal is to support the PCB as much as possible, which needs an accurate socket model.
4. Mini top and plunger.
5. Base.
6. Left-half mirror and print exports. Done (Stage 7).

## Status

**Stage 1 (reference layer): done on 14 Dec 2026, apart from the socket and the real PCB.**

- `sofle-choc-case.sc` holds 33 parameters: the Z stack, walls, posts, screws and base (`FLOOR_TOP`, `TRAY_BOT` and `BASE_H` are derived).
- Linked STEP components: PCB (placeholder from `out/ref_pcb.step`), encoder, knob, TRRS, battery, MCU_OLED, OLED, reset and power switch. All are in the board frame and placed with no transform.
- Switch and Keycap are in the footprint frame, each placed 29 times. The placements are in `components/switch_placements.json`, and which occurrence is which SW ref is in `components/occurrence_map.json`. The switch and keycap are built by `scripts/switch.json` and `scripts/keycap.json`: run `solidcraft-cli run scripts/switch.json --out components/switch.step`.
- Checks:
  - Every placed part's box matches the matching `out/ref_*` within 0.01.
  - 67 bodies.
  - `inspect.interference` gives 0 once these two placeholder overlaps are declared: encoder/knob (the placeholder knob is solid) and mcu_oled/oled (two blocks for the same stack).
- The MCP bridge needs `--allow-path <sofle-case>` (now in `~/.claude.json`). `file.insert_step` needs the target tab in front. Copying and moving occurrences, measuring and saving work on a tab in the background.
- **Socket (placed 29 times):** `components/hotswap.step` (Dan's model, pins 5.0 × 2.2). Its origin is the part centre, with Z = 0 on the face that sits against the PCB underside. Its pins at (−2.5, 0.8) and (2.5, −1.4) map onto the footprint's Ø3 holes at (0, 5.9) and (5, 3.7), so the offset is (2.5, 5.1, −`PCB_T`) from the switch centre. The matrices are in `components/socket_placements.json`, and `occurrence_map.json` has `socket_occurrence`. Checks: the pins on SW1 and SW27 (195°) are within 0.002 of the KiCad holes, full interference is 0, and all 29 sockets are exactly 0.2 above the tray floor.

**Stage 2 (tray): done, rebuilt clean on 14 Dec 2026.** The first version followed KiCad's faceted 0.2 mm arc segments, which left slivers, faceted corners and a broken chamfer, so it was taken out and rebuilt.
- **Master sketch `TrayPlan`** (at `TRAY_BOT`): the 10 long PCB edges as construction lines, each tied collinear to the PCB body's edge (`scripts/clean_outline.json`), with no arc segments. The inner wall loop is an offset of `WALL_GAP` and the outer loop an offset of `WALL_GAP + WALL_T`. The sketch is fully constrained (dof 0).
- The solid is built by `scripts/tray_rebuild.json`, `tray_lug.json` and `tray_features.json`. `TrayBlock` is the whole outline at full height, and `TrayPocket` cuts from `FLOOR_TOP` up. The vertical corners are real fillets: `CORNER_R` (4) on the sharp corners, with `CORNER_R − WALL_T` inside so the wall stays a constant thickness. `BEND_R` (10) covers the four gentle bends (2–21°), and the two notches take the inverse radii. After those come `FloorFillet` (R`TRAY_FILLET`), `UsbEndLug` (it follows `WALL_GAP + WALL_T`) with a real R`LUG_BLEND_R` 2.5 `LugBlend`, a single-loop `TopChamfer` that includes the lug, and `LugPilot`. Then the standoffs, OLED bosses, MCU opening, 6 countersunk M3 holes, slider pocket and stem, the USB slot and the TRRS hole and counterbore.
- Checks: the walls come to 38995.0 mm³ against 38995.1 by hand. With every feature the Tray is 37415.5 mm³ and 163 faces (it was 196). Full interference is 0. In a trial run, `WALL_T` 3.5, `WALL_GAP` 0.8, `CORNER_R` 5 and `FLOOR_T` 2.5 rebuild with no errors, and the box grows 0.7 per side. Clearances: TRRS 0.33 (it really overhangs the PCB edge, and its barrel isn't modelled yet). Reset: the part is now `components/reset.step` (built by `scripts/reset.json`), a 3.6 × 6 × 3.2 body plus a 1.6 (X) × 3 (Y) × 1 actuator on top (4.2 total), centred on RSW1's hole axis at KiCad (90, 77.5). The actuator's 3 mm side runs along the body's 6 mm side (confirmed by Dan). The FreeCAD `RESET_H` of 4.4 is out of date. It runs from x 88.2 to 91.8, which is 0.07 past the PCB edge at 88.27, and leaves 0.53 to the wall. The occurrence is back at the identity transform. The OLED bosses touch the PCB underside, as intended.
- Limitation: the slider, MCU opening, OLED trims and screw XY positions are plain numbers. The lug's tie to the corner is linear in `WALL_GAP + WALL_T` (exact for this corner's angle).
- TRRS opening rounded as in FreeCAD: `TrrsMouthRound` R`TRRS_MOUTH_R` 0.6 where the Ø8 counterbore meets the outer face, and `TrrsStepRound` R`TRRS_STEP_R` 0.5 on both edges of the step down to Ø5.7 (−0.70 mm³, 3 faces). Tray now 37410.6 mm³, 168 faces.
- **Stage 2 is done.** Next: stage 3, the plate.

**Parts on the PCB underside (14 Dec 2026):** these are in the `UndersideParts` component, built by `scripts/underside_parts.json`. Every diode and LED is on the back (Dan).
- **Diodes:** 30 SOD-123 boxes, 3.7 × 1.6 × 1.35, at the KiCad `crkbd-diode` positions and rotations, with the long axis along the footprint's x. D25's position agrees with Dan's photo.
- **LEDs:** 29 SK6812 MINI-E, 3.2 × 2.8, in each switch footprint's 3.6 × 3.1 cut-out at local (0, 4.699). They hang 1.3 below the PCB underside (z −1.6 to −2.9) and don't come up through the PCB (measured by Dan).
- **IC ("LEFT"):** SOT-23-6, 3.0 (body, along X) × 3.3 (across the leads, along Y) × 1.45, centred at (96.5, −93.47). Its nearest edge is 3.5 from the TH1 centre (measured by Dan). The 5.1K resistor (0603, 1.6 × 0.8 × 0.55) is at about (101.5, −95.5).
- TH1 = KiCad (91.5, 93.5), the OLED hole beside the TRRS pins. TH2 = (107, 93.5), the one beside D25.
- Clearances to the tray: every diode is 0.65 above the floor (−2.95 vs −3.6); D25 is 0.575 from the TH2 flat; LEDs 0.7 above the floor; resistor 1.45. `OledBossFlat_TH1_IC` cuts a flat on the TH1 boss at x = 95 − `OLED_IC_CLR` (1.0), so the boss is 1.0 clear of the IC (−4.26 mm³, as calculated). The IC's nearest point is now the floor, 0.55 below it. Full interference is 0, with only the two placeholder pairs declared.

**Power-switch slider (14 Dec 2026), made bigger for a 0.5 nozzle:** the `Slider` component, built by `scripts/slider.json`, plus the tray's `SliderPocket`/`SliderStemSlot` (now expression-driven).
- Parameters: `PSW_X` = `USB_X` − 1.6 (99.5), `PSW_TRAVEL` 1.5, `SLD_L` 9 (was 7), `SLD_STEM_W` 4.5 (was 3), `SLD_CLR` 0.25 (was 0.2), `SLD_SINK` 1.2 (pocket sunk into the floor), `SLD_ZCLR` 0.15, `SLD_FORK_CLR` 0.2, `SLD_TIP_R` 1.
- Slider: 3.05 thick (was 1.9), z −4.8 to −1.75. The stem is 2.0 proud of the wall (was 1.2) with R1 rounded tip corners. No grip feature: Dan said it was unnecessary, so it was removed (92.77 mm³). The fork straddles the lever (1.3 + 0.2 a side). Volume 94.39 mm³, as calculated.
- Tray: the pocket and wall slot are 6.5 × 3.35 through the wall, leaving 0.65 of floor under the pocket and about 2 of wall up to the USB slot. Tray 37344.5 mm³.
- Checks: swept ±0.75 along X with min 0.15 to the tray and PCB, and 0.2 to the switch lever at the centre. Full interference is 0. In a dry run, `SLD_STEM_W` 5, `SLD_SINK` 1 and `SLD_CLR` 0.3 rebuild with no errors.
- Still plain numbers: the Y positions (taken from the PCB edge at `PSW_X`: inner block face −36.782, wall line).

**Stage 3, the plate (14 Dec 2026), base plate done, ribs to come:** built by `scripts/plate.json`. The body `Plate` is at z `PLATE_TOP − PLATE_T` to `PLATE_TOP` (1.4–2.8).
- `PlatePlan`: one 12-line loop. Ten lines are collinear with the PCB edges, the same as `TrayPlan`. The open corner for the mini top is two lines set by `PLATE_MT_X` (KiCad x 111) and `PLATE_MT_Y` = 89 + `PLATE_MT_TRRS_CLR` (0.3 clear of the TRRS placeholder's edge at KiCad y 89). Dan's idea: the plate now runs over TH1/TH2, so the mini top clamps it there too. Corners are rounded concentric with the tray's: `CORNER_R − WALL_T − WALL_GAP`, `BEND_R − WALL_T − WALL_GAP`, and the notch radii `+ WALL_GAP`. The mini-top corner gets `PLATE_NOTCH_R` 1. The plate edge sits `WALL_GAP` (0.6) inside the wall.
- `PlateCutSk`: 29 squares, `SW_CUT`, drawn as expression polylines at each footprint's position and rotation (SW26 is at 120°, SW27 at 195°), plus the encoder cut-out `ENC_CUT_W` × `ENC_CUT_H` (15.6 × 13) centred at (100, −104.5). `PlateCutouts` cuts them through.
- `PlateScrew_TH3`…`TH7`: Ø`PLATE_SCREW_D` holes with a 90° countersink to `PLATE_CSK_D` on the five standoffs.
- `PlateScrew_TH1`/`TH2`: plain Ø`PLATE_SCREW_D` holes at (91.5, −93.5) and (107, −93.5). The mini-top posts stand on the plate (z 2.8) instead of the pad rings, and the M2 × 14 screws clamp the mini top, plate and PCB into the tray's OLED bosses. The stack is the same length as before, because the plate takes the place of 1.4 of post.
- Checks (after the TH1/TH2 extension): the volume is 8811.17, as calculated (+137.6 mm² × 1.4 − 2 holes). TRRS 0.3, controller 0.9, OLED 4.5, reset 8.8. Before the extension: the volume was 8631.19 against 8631.2 calculated (blank 16919.1 − 29 × 196 × 1.4 − encoder − holes). Full interference is 0. The plate's only contact with the tray is at the post tops, z 1.4. The encoder is 0.3 clear and the PCB 1.4 below. In a dry run, `SW_CUT` 13.9, `WALL_GAP` 0.8, `PLATE_T` 1.2 and `PLATE_MT_X` 111.7 rebuild with no errors.
- Not yet: the ribs under the plate (stage 3b), and the mini top itself. The front strip is no longer cut away: the mini top's front wall sits on the plate. Check with Dan: the small top-side parts near TH1/TH2 must be under about 1.2 tall, since the plate underside is 1.4 above the PCB.
- **Mini top sits on the tray (Dan, 14 Dec 2026):** the mini top's skirt rests on the full-height tray wall top (`WALL_TOP`), which helps hold it down. The tray isn't cut back for it anywhere.

**Plate under the mini top (Dan, 14 Dec 2026):** `scripts/plate_minitop.json`, run after `plate.json`.
- The plate now reaches to the OLED's front edge: `PLATE_MT_Y` = 75.4 + `PLATE_OLED_CLR` (0.3), across KiCad x 88.3–111. Dan confirmed nothing on the PCB top there is taller than about 1.2. The two mini-top screws at TH1/TH2 clamp it (`PlateScrew_TH1/TH2`, Ø2.4).
- `PlateJackNotch` cuts the plate's left edge back in one straight line at x 100 + `PLATE_MT_TRRS_CLR` (0.3 past the TRRS), from the back edge down to 0.3 below the jack. Dan wanted the step beside the reset trimmed away. The reset button (pressed from above) is in open space, 8.5 from the plate. The outside corner by the OLED is R1. The inside corner below the jack stays sharp: an R1 there would come within 0.01 of the jack.
- `PlateJackRib` (Dan): a rib `PLATE_EDGE_RIB_W` (1.5, three 0.5 lines) wide under the notch's straight edge. It runs from below the R1 corner to the bottom of the notch, down to the PCB top (z 0), so that edge bears on the PCB instead of floating 1.4 above it. It is 0.3 from the TRRS and +26.46 mm³ as calculated. It will merge into the stage 3b rib lattice.
- `PlateMtFootPocket`: the mini top is screwed at three corners (TH1, TH2, USB-end lug). Its fourth corner, the back-inner corner beside the controller, gets a foot that stands on the PCB. The plate is pocketed for it from `PLATE_MT_X` to + `PLATE_FOOT_W` (1.2), from the back edge down to KiCad y `PLATE_FOOT_Y1` (41), with R1 on the outside corner. That leaves about 2 to SW1's cut-out and bare PCB for the foot at x 110.4–111.9 (0.3 from the controller and from the pocket wall). The foot should carry a shoulder that bears on the plate round the pocket, to pinch the plate there.
- Checks: the plate is 9033.70, as calculated at each step (+285 extension, −7.63 foot pocket, −80.06 straight notch, +26.46 edge rib). Clearances: TRRS 0.3, OLED 0.3, controller 0.9, reset 8.5. Full interference is 0. In a dry run (`PLATE_MT_X` 111.5, `PLATE_OLED_CLR` 0.5, `PLATE_FOOT_W` 1.0, `PLATE_MT_TRRS_CLR` 0.4; run before the notch was straightened), each clearance follows its parameter with no errors.

**Stage 3b, the plate's underside fill (14 Dec 2026):** Dan wants the plate to bear on the PCB "as much as we can get away with". Built by `scripts/plate_fill.json` (after `plate.json` and `plate_minitop.json`).
- `PlateFill` extrudes the plate's whole underside face (6425.4 mm²) down to the PCB top (z 0), so it inherits every cut-out, notch, fillet and hole. `PlateFillKeepOuts` then cuts `RibKeepSk` out of it. That sketch holds:
  - 29 switch pockets of `RIB_POCKET` (15.6), at each footprint's rot − 180;
  - the 58 bare top-side hotswap pads of the reversible footprint (local (−7.9, 3.7) and (2.8, 5.9), 1.6 × 2.2) and the 100 `front_pads.json` pads under the plate, each + `RIB_PAD_CLR` (0.6);
  - Ø`RIB_POST_D` (4.6) round the five posts;
  - the encoder cut-out + `RIB_ENC_CLR` (1);
  - the small-parts zone round TH1/TH2 (KiCad x 87–111, y from the TRRS notch line to 99).
- `PlateFillSliverTrim`: nine slivers 0.2–0.8 wide, found with a FreeCAD opening of 1.2 (shrink 0.6, grow 0.6) on an exported STEP, were cut out with small rectangles. Those rectangles are fixed numbers: re-run the sliver check if the keep-out parameters change. One rib (SW1–SW7) came loose from the rest of the fill, but joins the plate.
- `PlateThBosses` (Dan: "no material under these screw holes"): Ø`PLATE_TH_BOSS_D` (6.4) bosses down to the TH1/TH2 pad rings, bored Ø`PLATE_SCREW_D` through the full height (`PlateThBossBore`). `PlateThBossPadTrim` keeps them `RIB_PAD_CLR` clear of the TRRS pin pads (J2) and D25's bare top pads.
- Checks:
  - Every step matched its calculated volume: fill 8995.53 → 6142.02 after the keep-outs (the overlap was measured first, 2853.51); → 6119.89 after the sliver trim; the plate after joining is 15153.59; the bosses add 71.04, so the plate is now 15224.63.
  - Contact with the PCB is 4387 mm² before the trims (FreeCAD's ribs gave about 4260).
  - Clearances: all 29 switch housings 0.9; tray wall 0.6; OLED, TRRS and encoder 0.3.
  - Full interference is 0.
  - In a dry run, `RIB_POCKET` 16, `RIB_PAD_CLR` 0.8 and `RIB_POST_D` 5 rebuild without errors.
- To print, lay the plate top-face down (`body.print_face`, not set yet); the fill then points up with no supports.

**Pins moved from the tray to the plate (Dan, 14 Dec 2026):** `scripts/plate_pins.json`. The tray's walls locate the PCB well, so the PCB's five mounting holes now locate the plate instead, which is the frame the switches use.
- Tray: `Post_TH3`…`TH7` deleted (`POST_D` deleted too). The tray's Ø`BOSS_D` bosses still carry the PCB at −`PCB_T`. `PLATE_PILOT_Z0` = `TRAY_BOT` − 0.5, so the Ø1.8 pilots run through the boss and floor (the base covers them). Tray 37231.17, as calculated (−98.02 posts, −15.27 pilots).
- Plate:
  - `PlatePostBosses`: Ø`PLATE_POST_BOSS_D` (6.4) rings down to the Ø4.7 pad rings. `PlatePostBossTrim` trims them back to the switch pockets and the bare hotswap pads, because the pockets come within 1.7–2.4 of the holes.
  - `PlatePin_TH*`: Ø`PLATE_PIN_D` (3.6) pins through the PCB, stopping `PLATE_PIN_GAP` (0.1) above the tray boss, so the screw clamps plate → PCB → boss.
  - `PlatePinBore_TH*`: Ø`PLATE_SCREW_D` bores the full height, below the existing countersinks.
  - The pins have 0.25 a side in the Ø4.1 PCB holes and a 0.6 wall round the screw.
- Screws are now **M2 × 8 countersunk** (tip at z −5.2), with about 3.6 of thread in the boss and floor. Dan has a kit of every M2 length.
- `PlateOledPadFill` (Dan: the T-shaped gap beside the OLED isn't needed): a 4.32 × 6.3 block at KiCad x 101.3–105.62, y 75.7–82.0 (extended to 82.0 to close a 0.08 slit at its corner with the edge rib) fills over the R1/R2/P1/P2 through-hole pads and the J3 strip. It is +20.07 (35.74 block − 15.68 overlap, measured before joining). Fixed numbers. `PlateOledCornerFill`, an R`PLATE_NOTCH_R` disc on the notch corner's centre, fills the quarter-round under the plate's R1 corner that the block and rib missed (+1.10).
- Gap check (FreeCAD slice of the exported plate at z 0.7 against z 2.1, mini-top area): the only voids left are the SW13/SW19 pocket and the intended small-parts zone round the TH1/TH2 bosses. The plate is 15453.71.
- Checks:
  - Plate 15432.55 against 15432.52 from a grid estimate; with the patch, 15452.61.
  - Pins 0.1 above the tray bosses; OLED and TRRS 0.3; full interference 0.
  - In a dry run, `PLATE_PIN_D` 3.8, `PLATE_PIN_GAP` 0.2, `PLATE_POST_BOSS_D` 6 and `PLATE_SCREW_D` 2.2 rebuild without errors.

**Underside simplified (Dan, 14 Dec 2026): `scripts/plate_simplify.json`.** Nothing on the top side of this PCB stands proud apart from the switches, encoder, TRRS jack and OLED, so the pad keep-outs were pointless.
- **What was removed:**
  - All the hotswap-pad and "front pad" squares in `RibKeepSk`, plus the TH1–TH2 zone, the post circles and the TH pad squares.
  - `RibSliverSk`/`PlateFillSliverTrim` (only there to clean up after the pad keep-outs).
  - `PlateThPadSk`/`PlateThBossPadTrim` (J2/D25 pads).
  - `PlatePostBossSk`/`PlatePostBosses`/`PlatePostTrimSk`/`PlatePostBossTrim` (the solid fill now surrounds every screw).
- **What's left below the plate:**
  - a `RIB_POCKET` (15.6) square recess under each switch cut, for the clips to latch into;
  - the encoder keep-out;
  - the edge cut-outs for the OLED and TRRS.
  
  The fill is flush with the PCB top everywhere else, including round all seven screws. `PlateThBosses`, the pins and the bores stay.
- **Checks:**
  - Plate 16063.14 (dry run predicted the same); faces 672 → 324.
  - Full interference 0.
  - The section drawing is `plate_underside.png`.
  - Two 0.004 mm² faces at TH3/TH5, where the Ø3.6 pin's edge meets the switch recess, are geometric noise.
- **Note:** `scripts/plate_fill.json` still builds the old keep-outs; run `plate_simplify.json` after it, or edit the master directly.

**Posts back on the tray (Dan, 14 Dec 2026): `scripts/posts_to_tray.json`.** With the pins on the plate, the M2 × 8 only had 3.6 mm of thread, in the 2 mm boss and 2 mm floor under the PCB.
- **Plate:** `PlatePin_TH*` deleted (with `PLATE_PIN_D`, `PLATE_PIN_GAP`, `PLATE_POST_BOSS_D`). `PlatePostRecess_TH*` cuts a Ø`POST_D + 2·POST_CLR` (3.9) recess in the fill, from the PCB top up to the plate layer (z 0–1.4). The posts still locate the plate, and the countersunk bore above stays.
- **Tray:** `TrayPost_TH*` are Ø`POST_D` (3.6) posts on the Ø7 bosses, from −`PCB_T` up through the PCB holes (0.25 a side in Ø4.1) to `POST_GAP` (0.1) under the recess ceiling, at z 1.3. The plate bears on the PCB, not the posts. `TrayPostPilot_TH*` carries the Ø1.8 pilot up the post (0.9 wall).
- **Thread:** the M2 × 8 countersunk now has about 6.5 mm (z 1.3 → −5.2).
- **Checks:**
  - Tray 37341.87 (+110.69, calculated 110.7); plate 15968.91 (−94.23, calculated about −94.4).
  - Interference 0; post top 0.1 under the plate.
  - In a dry run, `POST_D` 3.8, `POST_CLR` 0.2 and `POST_GAP` 0.2 rebuild without errors.
- **Recesses removed (Dan: the plate underside sits right on the PCB at the screws, with no clearance): `scripts/posts_flush.json`.**
  - `PlatePostRecess_TH*` and `POST_CLR` deleted.
  - `TrayPost_TH*` now run from −`PCB_T` to −`POST_GAP` (z −0.1), just below the PCB top, so they never hold the plate up. The plate is located by the screws only.
  - Thread: about 5.1 mm (z −0.1 → −5.2).
  - Checks: tray 37288.43 (calculated 37288.43); plate 16020.73, solid on the PCB with only the Ø2.4 bores at the screws; post tops 0.1 under the plate. Interference 0.

## Stage 4: mini top and reset plunger (14 Dec 2026)
Built by `scripts/minitop.json`; the plunger steps are in the conversation batch (parameters `RESET_H`, `PLUNGER_*`, `PL_*`). Body `MiniTop`, 5022.94 mm³.
- **Plan (`MtPlanSk` at `WALL_TOP`):** the tray's chamfer line (PCB edge + 2.8) from the inner edge to `MT_WALL_X1` (111.4, 0.4 clear of SW1/SW7/SW13's keycaps, so no keycap cuts are needed), and from the back edge to `MT_FRONT_Y` (97). `MtEar` is a Ø`LUG_D` ear on the tray's USB-end lug, blended R`LUG_BLEND_R` (`MtEarBlend`), the same as the tray.
- **Heights:** slab `MT_Z0` (`OLED_H` 9.4 + 0.3) to `MT_TOP` (11.3). `MtCavity` is the tray's inner profile (TrayPlan l21–l30) cut from `WALL_TOP` − 1 up to `MT_Z0`, so the skirt sits on the tray wall top.
- **Walls:**
  - `MtInnerWall` (x `MT_WALL_X0`–`MT_WALL_X1`, 110–111.4) stands on the plate at `PLATE_TOP`.
  - `MtInnerWallLow` (110 → `PLATE_MT_X` − `MT_PLATE_CLR`, y 36.6–75.4) drops to the PCB beside the controller. It overlaps the rough `mcu_oled` block by the known 0.1, declared in the interference check (the FreeCAD test fit set this position).
  - `MtFoot` fills the plate's foot pocket to 0.3 from its walls (x to 111.9, y to 40.7) and stands on the PCB.
  - `MtFrontWall` (`MT_FRONT_T` 3.5 deep) and the `MtPost_TH*` posts (Ø6.5) stand on the plate top. `MtPostBridge` closes the slot between the TH1 post and the skirt.
- **Openings:**
  - `MtOledWindow`: 6.6 × 21.6 at the slab underside (the FreeCAD window + 0.5), with a 1.5 chamfer flare (`MtWindowFlare`).
  - `MtUsbSlot` reuses `UsbSlotSk`; `MtTrrsHole`/`MtTrrsCounterbore` are the tray's cylinders; `MtKnobCut` is Ø`ENC_KNOB_D` + 2·`ENC_KNOB_CLR`.
- **Reset:** `MtResetGuide` is a Ø6.4 boss, z 8–9.7. `MtPlungerHole` is Ø3.4; `MtCollarRoom` is Ø5.6 below the guide.
- **Plunger:** body `Plunger`, 70.20 mm³ (70.3 calculated).
  - Foot 1.2 × 2.2, `PLUNGER_GAP` 0.2 above the 4.4 button top (0.4 above the lower placeholder).
  - 45° cone up to a Ø4.8 collar, which stops 0.4 under the guide (captive).
  - Ø3 head, 1 mm proud, with a 0.4 chamfered tip. The head has 0.2 a side in its bore.
- **Screws (Dan: heads flush or slightly recessed, maximum bite into the tray):**
  - **TH1/TH2: M2 × 16** pan head (Dan's are Ø3.5 × 1.2). They sit in Ø`MT_HEAD_D` 4.0 × `MT_HEAD_H` 1.4 counterbores, so the heads are 0.2 below the top. Seat at z 9.9, tip at −6.1. That gives 4.0 of thread through the whole tray boss and floor (−1.6 → −5.6), with the tip 0.5 past the tray bottom. **The base needs a small relief (Ø2.4 × 1) under TH1/TH2.**
  - **Ear: M2 × 14**, tip at −4.1 inside the lug's blind pilot (bottom −4.8): 6.6 of thread.
- **Checks:**
  - Seats on the tray wall top, the plate top and the PCB (0); OLED 0.3, TRRS 0.33, reset 0.53, knob 1.0, encoder 1.3, switches 1.65.
  - Full interference 0, declaring only the `mcu_oled` rough block.
  - Hole sizes and heights confirmed from the measured cylinders.
  - In a dry run, `OLED_H` 9.8, `MT_FRONT_T` 4, `MT_HEAD_D` 4.2 and `MT_WALL_X0` 110.1 rebuild without errors.
  - Render: `minitop.png`.
- **Not yet:**
  - the FreeCAD build's R1 internal fillets where the walls, posts and guide meet the slab;
  - the R0.6/R0.5 rounding on the mini-top half of the TRRS opening;
  - print faces: the mini top prints top face down, the plunger standing on its foot with a brim.

### Mini top reshape (2026-12-14)
- Slope: full height (MT_TOP 11.3) back of y_K MT_RAMP_Y0 = 82, dropping MT_DROP = 2.6 to the front edge (y_K 97, top 8.7). MtRampCut (YZ sketch, cut) + MtRampSlab (YZ sketch, constant MT_T underside). Script `scripts/minitop_ramp.json`; TH1/TH2 screw/head and the knob cut were re-made after it.
- TH1/TH2 counterbores follow the slope and sit an extra MT_DROP·(MT_HEAD_D/2)/15 ≈ 0.35 deeper so the head's downhill edge stays below the surface. Seat ≈ 7.56 → **M2 × 14** (was × 16), tip ≈ −6.4, 4.0 mm in the post/tray; base still needs the Ø2.4 × 1 relief under the tips.
- Outline grown to the tray's outer face (MtPlanSk left edge x 84.675, back edge on the tray's back line) and MtBaseChamfer (TOP_CHAMFER) on the outer bottom edges, so the tray/mini-top joint is a symmetrical V like the rest of the top edge.
- MtCorners R2.5 (MT_CORNER_R; R3 doesn't fit at the back-right skirt, max 2.81) on the three outer vertical corners.
- TRRS: MtTrrsMouthRound (TRRS_MOUTH_R) and MtTrrsStepRound (TRRS_STEP_R), mirroring the tray's half.
- MtInnerFillets R1 (MT_INNER_R): inner wall, front wall and reset guide to slab underside.
- Checks: MiniTop 5197.45 mm³; interference 0 against everything (mcu_oled pair declared); clearance to knob/trrs/keycap 13/plunger/encoder clean; rebuild dry run (MT_DROP 2, MT_RAMP_Y0 84, MT_CORNER_R 2) 0 failing features.
- Keys-side tidy:
  - MtFoot deleted. MtInnerWallLow now runs x MT_WALL_X0 → MT_WALL_X1 (flush with the wall above) and y_K 36.0 → PLATE_MT_Y − MT_PLATE_CLR, 0.1 short of the tray's inner edge, which closes the slit.
  - The plate notch follows the wall: PLATE_MT_X = MT_WALL_X1 + MT_PLATE_CLR (111.7). PlateFootSk, PlateMtFootPocket and PlateMtFootRound are deleted, along with PLATE_FOOT_W and PLATE_FOOT_Y1. Plate 15959.15.
- MtTopChamfer: MT_TOP_CHAMFER 0.8 round the whole top outline, including the corner radii and the ear.
- MtBaseChamfer still wraps 0.4 onto the keys-side face at the back-right corner, ending at the tray's inner edge. A finishing fillet there tops out at R0.23, so none was added.
- Checks: MiniTop 5206.35; full interference 0 (162 bodies); rebuild dry run (MT_TOP_CHAMFER 0.6, MT_DROP 2, MT_WALL_X1 111.2): no errors, and the plate notch follows the wall.

## Stage 5: base (2026-12-14)
Scripts: `scripts/base_block.json`, `base_lug.json`, `base_features.json` (in that order). Body `Base`, z TRAY_BOT − BASE_H (−18.0) → TRAY_BOT (−5.6).
- **Block (loft, not a tapered extrude):** a 25° draft over 12.4 moves the walls in BASE_INSET = BASE_H·tan(BASE_DRAFT) = 5.78, which is more than the R4 corners and the R3.2 lug, so a tapered extrude or sketch offset of the real outline is refused ("the taper closes the profile" / "offset collapses an arc"). Instead:
  - `BaseTopSk` at TRAY_BOT: the 10 PCB-edge construction lines of TrayPlan projected, offset WALL_GAP + WALL_T, corners filleted with the tray's own radii (CORNER_R, CORNER_R − WALL_T, BEND_R, BEND_R − WALL_T). It is exactly the tray's bottom outline (bbox matches the tray to 1e-6).
  - `BaseBotSk` at TRAY_BOT − BASE_H: TrayPlan's outer lines l31–l40 offset BASE_INSET inward; convex R4 corners become BASE_FOOT_R (0.5), bends BEND_R − BASE_INSET, concave corners grow by BASE_INSET.
  - `BaseBlock` = loft between them, 170517.92 mm³ (≈170,000 by hand).
- **Lug:** `BaseLug` lofts the ear shape (tray lug arc R LUG_D/2 + both R2.5 blends, closed inside the body) from the tray's exact arc points at the top to the same shape shifted (+BASE_INSET, −BASE_INSET) at the bottom, so it leans in with the sides like FreeCAD's. +300.24 mm³. A slanted fillet blend failed (SMLib), hence the loft. The ear points are plain numbers (+ BASE_INSET), like the tray lug's; LUG_BLEND_R doesn't drive them.
- **Cut-outs** (`base_features.json`, Base 127811.65 = calculated):
  - `BatteryBay`: BAY_X0/BAY_Y0 (KiCad 93, 42), (BATT_W + 2·BATT_CLR) × (BATT_L + 2·BATT_CLR) × (BATT_H + BATT_CLR) = 52.6 × 72.6 × 10.8 down from TRAY_BOT; floor BASE_FLOOR 1.6. Side walls beside the bay ≈ 3.3 at the bay floor.
  - `WirePocket`: the tray's MCU floor opening (KiCad 89.5–113 × 39.5–80), WIRE_POCKET 3 deep.
  - `TopInsert1–6`: Ø INSERT_D 4 × INSERT_L 6 under the tray's six M3 CSK holes.
  - `TipRelief_TH1`: Ø MT_SCREW_D × MT_TIP_RELIEF 1.5 under TH1 (M2 × 14 tip ≈ −6.4). TH2's tip lands in the battery bay, so no relief there.
  - `BottomInsert1–6` (Ø4 × 6 from the underside, for the steel plate) at (108,−134) (203,−119) (205,−49) (150,−64) (154,−125) (173,−44); `FootPocket1–4` (since deleted, see Feet moved to the corners). Picked with the FreeCAD rules (≥6 from the bottom edge, ≥3.5 from the bay, ≥8 from top inserts; feet ≥8.25 from the edge, ≥6.25 from the bay, ≥10.45 from inserts). The fourth foot is mid-top-edge because the top-inner corner is over the bay. Plain numbers: re-pick if the outline changes.
- Checks: interference Base vs all bodies 0; clearance to battery/tray clean (battery sits on the bay floor, 0.8 round the sides and below the tray). Cylinder check: all 17 holes at the planned centres, radii and depths. Rebuild dry run (BASE_DRAFT 20°, BATT_H 9, LUG_BLEND_R 2): no errors, base bottom moves to −17. (WALL_T 3.5 breaks the existing PlateCorners fillet, not the base.)
- Print face: `body.print_face` Base on its underside (F554:end). The app reports print faces aren't saved with the design, so mark them again before export.
- Not yet: steel plate + DXF, bay corner radii (battery is a sharp box placeholder), left mirror, exports.

## Stage 6: steel bottom plate (2026-12-15)
Script: `scripts/steel_plate.json`. Body `Steel` (material Steel), z TRAY_BOT − BASE_H − STEEL_T (−20) → −18, under the base.
- **Outline:** `SteelBlank` extrudes `BaseBotSk` (the base's bottom outline) STEEL_T downward and `SteelLug` joins `BaseLugBotSk`, so the plate is exactly the base footprint and follows BASE_DRAFT / BASE_H / the tray outline. 139.0 × 107.7 × 2, 24398.02 mm³, **191.5 g** (FreeCAD: 139 × 107, 191 g).
- **Holes:** `SteelHole1–6` = `solid.hole` from the underside, Ø STEEL_HOLE_D 3.4 through, 90° countersink to Ø STEEL_CSK_D 6.4, at the BottomInsert centres. `SteelFoot1–4` = Ø FOOT_D × FOOT_DEPTH pockets from the underside at the FootPocket centres. They removed 479.34 mm³ (calculated 479.4). The positions are the same plain numbers as the base's, so change both together.
- Checks: interference Steel vs all 0. `body_topology` puts all six bores at the insert centres (r 1.7). Rebuild dry run (BASE_DRAFT 20°, STEEL_T 1.5, STEEL_CSK_D 6): no errors, plate follows.
- **DXF:** `out/steel_right.dxf` (R12, mm, looking at the top face). Made by exporting the top face (`file.export_face_dxf`, body Steel, point on z −18) and running `python3 scripts/steel_dxf.py <raw.dxf> out/steel_right.dxf`, which puts the outline on OUTLINE and the Ø3.4 circles on THRU_3.4, and adds CSK_6.4_UNDERSIDE and POCKET_10.5x0.8_UNDERSIDE (feet list kept in the script). `--mirror` writes the left one. Outline: 22 lines/arcs, closed within 0.001.
- Screws: M3 countersunk into the 6 mm bottom inserts; 2 steel + 6 insert → M3 × 8 max (× 6 sits 4 into the insert).

### Feet moved to the corners (2026-12-15)
The first feet (FreeCAD rule: nearest bbox corners, kept 6.25 off the battery bay) left the top-left corner with no foot, because the bay fills it. Checked against the switch centres from `cad/pcb-geometry.json`: the encoder (SW25) was 19 mm outside the support line (the outer edge of the pads), and three keys were outside it too, so the board tipped. Script `scripts/feet_corners.json`:
- `FootPocket1–4` deleted: the base has **no foot recesses** now. Its floor is only BASE_FLOOR 1.6 under the bay, and the top-left foot is over the bay. Stick-on feet go on the flat underside; the steel keeps its 0.8 pockets.
- `SteelFoot1–4` at (98,−134) thumb tip, (99,−48) top-left under the controller, (215,−53), (215,−112). Each is 8.25 or more from the edge. Every switch and the encoder is inside the pads' support line, apart from one key 0.3 mm outside (effectively on it).
- `BottomInsert1` / `SteelHole1` moved (108,−134) → (109,−133) to keep 10.45 from the thumb foot (CSK + foot + 2). All the other inserts are 10.77 or more from a foot.
- Base 128088.73 (+4 recesses = calculated), Steel 24398.02 (unchanged). Interference 0. Rebuild dry run (BASE_DRAFT 20°, FOOT_D 12) clean. DXF regenerated (`steel_dxf.py` feet list updated).

## Stage 7: left half and exports (2026-12-15)
Dan did a full right-hand assembly ("it all fits great").
- **Left = X-mirror, inside the master.** `LeftHalfMirror` (`solid.mirror`, plane YZ) at the end of the timeline copies Tray, Plate, MiniTop, Plunger, Base, Steel and Slider to `*_L` bodies at −x. They are a feature of `sofle-choc-case.sc`, not a separate file, so every parameter and feature change flows to the left automatically. A dry run with MT_DROP 2 / BASE_DRAFT 20° changed each left body by exactly its right twin's delta.
- Why a plain mirror is right here: the left PCB is the same reversible board flipped, so every part position mirrors. The only per-switch handedness (hotswap socket shape, switch pins) touches nothing in the case: the tray's socket floor is flat and the plate's clip pockets are square. The pad keep-outs that weren't mirror-safe were removed earlier. The reference parts (PCB, switches, sockets…) are not mirrored; only the printed/CNC parts are.
- Checks: left volumes equal the right to 1e-9 (Tray_L 37288.43, Plate_L 15959.15, MiniTop_L 5206.35, Plunger_L 70.20, Base_L 128088.73, Steel_L 24398.02 / 191.5 g, Slider_L 92.77). Interference among the left bodies 0.
- **Exports (`out/`, made by `scripts/export_both.json`):** `<part>_<side>.stl` (fine, laid on the print face) and `.step` for tray, base, plate, minitop, plunger, slider; `steel_<side>.step` + `.dxf`. Print faces set before export (not saved with the design, so the script sets them each time): tray floor down, base underside down, plate top down, mini top top-face down, plunger on its foot, slider flat on its underside. All STLs closed (no open edges), z min 0, left/right volumes identical.
- Steel DXF: `steel_dxf.py` on the right top-face export, `--mirror` for the left. The left file was checked against SolidCraft's own face export of `Steel_L`: every entity agrees within 0.001.
- To re-export after a change: run `scripts/export_both.json` as one batch (`rollback: false`), then the two `steel_dxf.py` lines above on `out/steel_right_raw.dxf`, then delete the raw files:
  `python3 scripts/steel_dxf.py out/steel_right_raw.dxf out/steel_right.dxf` and `python3 scripts/steel_dxf.py out/steel_right_raw.dxf out/steel_left.dxf --mirror`.

## Joint chamfers (2026-12-15)
Dan: the tray/base joint is two printed edges meeting, so give it a V like the tray/mini-top joint, a little smaller; and the mini top's bottom chamfer was missing on the short stretch between the TRRS mouth and the front corner. Script `scripts/joint_chamfers.json`.
- `MtTrrsFrontChamfer`: TOP_CHAMFER on the mini top's bottom outer edge from the TRRS mouth round (y −90.6) to the R2.5 front corner, and round the corner arc (`tangent_chain: false`; adding them to `MtBaseChamfer` failed, the chain ran into faces too narrow for 0.8). −2.51 mm³.
- `BASE_JOINT_CHAMFER` = 0.6 (TOP_CHAMFER is 0.8). `TrayBottomChamfer` on the tray's outer bottom loop (same picks as `TopChamfer`, z −5.6): −88.95 mm³ (0.18 mm² × ≈494 mm of outline).
- The base could not take a `solid.chamfer`: the lug loft meets the drafted block along a tangent seam, and SMLib refuses a blend round that vertex (and a boolean cut across it). So the base chamfer is a **cut by a tapered ring**: `BaseJointSk` (at TRAY_BOT) projects the tray's bottom face (same outline as the base top, lug included) plus a big rectangle; `solid.extrude` of the region outside the outline (point pick (70,−90), `exact_regions`), from TRAY_BOT − BASE_JOINT_CHAMFER up 2× that, taper +45°. At the top face it removes BASE_JOINT_CHAMFER, and it meets the 25° wall 0.41 down (≈0.45 along the slope). To avoid the seam the cut is applied before the lug is joined: `BaseTopChamfer` sits right after `BaseBlock`; `BaseLug` now makes a separate body `BaseLugPart`, `BaseLugChamfer` cuts it with the same sketch, and `BaseLugJoin` (`solid.combine`) joins it to `Base`. Base −60.96 mm³ (calculated 0.123 mm² × 494 ≈ 60.7).
- **Lug lean fixed** on the way: the lower lug sketch was shifted (+BASE_INSET, −BASE_INSET), but the back wall runs at 2.2353°, so the lower ear sat 3.8 % too far in and met the back wall at a near-tangent sliver. `BaseLugBotSk` now shifts y by −BASE_INSET·BASE_LUG_LEAN_Y, with BASE_BACK_ANG 2.2353° and BASE_LUG_LEAN_Y = (1 − sin BASE_BACK_ANG)/cos BASE_BACK_ANG = 0.96173, which keeps the ear tangent to both drafted walls. Base +6.56 mm³; the steel outline at the lug moves 0.22 mm (+2.06 mm³). `LeftHalfMirror` was deleted and re-added at the end, so the left half has all of this.
- Checks: interference 0 across both halves (MiniTop/mcu_oled declared). Rebuild dry run (BASE_DRAFT 20°, BASE_JOINT_CHAMFER 0.4, WALL_GAP 0.7) clean on both halves. Exports and both steel DXFs regenerated.

## Mini top: keys-side wall leans in (2026-12-16)
Dan: more visual clearance between the mini top and the keys, by moving the top edge in, not by thinning the wall. Script `scripts/minitop_lean.json`.
- Params `MT_LEAN` 2 mm (how far the outer face has moved in at MT_TOP) and `MT_LEAN_Z0` 6 mm (pivot: keycap bottom / switch top, and the top of the controller block, so nothing below it moves). The face leans 20.7°.
- `MtLeanIn` (after `MtInnerWall`): joins a wedge on the inner face from MT_LEAN_Z0 up to MT_Z0, parallel to the outer lean, so the wall stays MT_WALL_X1 − MT_WALL_X0 = 1.4 thick. It goes before the ramp cut, so the ramp trims it like the rest of the wall.
- `MtLeanOut` (after `MtRampSlab`): cuts the outer face from x MT_WALL_X1 at MT_LEAN_Z0, leaning in by MT_LEAN at MT_TOP.
- Picks updated on `MtCorners` (both outer corners: the vertical part below the pivot plus the leaning part), `MtInnerFillets` and `MtTopChamfer`.
- How far the top edge moves in: 2.0 at full height (back), ≈1.25 at TH2, ≈1.0 at the front corner (top 8.7).
- What limits it is the TH2 head counterbore (Ø4 at x 107): the flat top between it and the top chamfer is 0.35 at its narrowest (it was ≈1.6), and widens to ≈1.4 of wall 0.8 down. MT_LEAN 1.5 would leave ≈0.66.
- Checks:
  - MiniTop 5203.84 → 5026.79 mm³, and MiniTop_L is the same.
  - The new face's normal is (0.9356, 0, 0.3531), i.e. 20.7°.
  - Interference 0 on both halves; no keycap, OLED or plate clearance below 0.
  - Rebuild dry run (MT_LEAN 1.5, MT_LEAN_Z0 5.5, MT_DROP 2) clean, and the left follows it.
  - The mini-top STLs are closed.
  - Re-exported and saved.

## Base tilt (2026-12-19)
Dan: the front is too high to type on; raising the back is fine. He has only the 10 mm battery. He chose 8°, front kept as thin as possible, battery rotated. Script `scripts/base_tilt.json`.
- **Why the battery decides it:** the base is 12.4 because of the battery (10 + 0.8 + 1.6 floor), and the bay uses that full height. So a tilted bottom has to pivot at the bay's front-bottom corner: anything behind it may go lower, anything in front can rise. Turning the battery sideways moves that corner from y 114.6 to 94.6, which gives 20 mm more lever for the front. A sideways bay ran over TopInsert2 (tray screw under PCB hole 150.3, 55.3), so that insert is gone. The tray's countersunk hole there stays and is unused.
- **Params:**
  - BASE_H0 = BATT_H + BATT_CLR + BASE_FLOOR (12.4).
  - BASE_TILT 8°.
  - BASE_PIVOT_Y = BAY_Y0 + BATT_W + 2·BATT_CLR (94.6).
  - BASE_BACK_Y 30.
  - BASE_H = BASE_H0 + (BASE_PIVOT_Y − BASE_BACK_Y)·tan(BASE_TILT) + 3 mm (24.48): only the loft's depth now, deep enough for the tilted bottom and steel at the back.
  - BASE_INSET = BASE_H0·tan(BASE_DRAFT), so it stays 5.78. A 25° draft over 24.5 would insert 11 and collapse the R7/R10 bends. The walls are now 13.3° steady over the loft depth.
- **Features:**
  - `BatteryBay` redefined sideways (length BATT_L + 2·CLR along x, width BATT_W + 2·CLR along y). The battery reference (occurrence 14) is turned 90° to x 93.8–164.8, y −42.8…−93.8.
  - `BaseTilt` (YZ sketch `BaseTiltSk`, cut) removes everything below the plane z = TRAY_BOT − BASE_H0 + (−BASE_PIVOT_Y − y)·tan(BASE_TILT).
  - **Steel:** `SteelBlank`/`SteelLug`/`SteelLugJoin` loft a second copy of the base shape (block + lug). `SteelTopCut`/`SteelBotCut` keep the slab between the tilted plane and STEEL_T below it, measured square to it. A sketch on the tilted face can't be used: its projected outline has spline corners that don't close. The plate edges therefore continue the base walls' draft (≤0.5 mm over 2 mm). A laser-cut plate is square-edged to the top-face outline, which is what the DXF gives.
  - `SteelHole1–6`, `SteelFoot1–4` and `BottomInsert1–6` are `solid.hole`s with direction (0, sin BASE_TILT, cos BASE_TILT), so they are square to the bottom and follow the tilt. Their positions are plan (x, y) on the plane, as expressions.
- **Inserts** (plan): (109,−130) (203,−119) (205,−49) (125,−50) (154,−125) (173,−44). 1 and 4 moved:
  - (109,−133) was too close to the thin front. At (109,−130) the base is 7.4 thick, leaving 1.5 above the insert.
  - (150,−64) is now inside the bay. At (125,−50) it sits under the back of the bay, where the floor is 7.9, leaving 1.9 to the bay.
  - Feet unchanged in plan: (98,−134) (99,−48) (215,−53) (215,−112). The tilted bottom outline is the same or larger everywhere, so their edge margins are no smaller than before.
- **Numbers:**
  - Front edge of the base 4.5 mm.
  - Base min z −26.30 at the back. Base 128034 → 150653 mm³ (+29 g PLA).
  - Steel 26867 mm³, 211 g, 146.8 × 114.9 flat.
  - Heights off the desk (with steel): front thumb keycap tops ≈ 21.7 (was 29), case front edge ≈ 14.6 (was 22.5), back row keycaps ≈ 36.
- **Checks:**
  - Interference 0 for Base, Steel, Base_L, Steel_L and the battery against everything.
  - Base/battery and Base/tray clearance clean.
  - Rebuild dry run (BASE_TILT 6°, BASE_DRAFT 20°, STEEL_T 1.5): no errors, base min z −24.32 (calculated −24.2), left follows, interference 0.
  - Base STLs closed and laid on the tilted bottom (print height 21.07). Left and right equal.
- **DXF:** SolidCraft's face DXF of the tilted top face is the face flattened (x unchanged, y × 1/cos tilt). Its corners are 346 cubic spline pieces. `steel_dxf.py` now turns each piece into 8 lines (R12; 2778 outline lines, 0 open ends). It also fits the plan→face map from the six holes and checks it (it recovers 8.000°) before placing the feet pockets, so `FEET` and `INSERTS` in the script are plan coordinates.
- Print: base on its tilted underside (`export_both.json` picks (±180, −90, −18.64654)). Everything else unchanged.

## Slider pocket: room to fit the slider (2026-12-20)
Dan couldn't get the slider in. The stem leaves through a closed window in the back wall, and the slider's block sits in a pocket sunk 1.2 into the floor with only 0.65 behind it. So the 3.5 mm stem could never be pushed out through the wall: lifting the block out of the pocket also lifts the stem above the window.
- `SLD_LOAD` 3.5 mm: `SliderPocket` now runs SLD_LOAD further back (y −37.432 − SLD_LOAD; width 2.85 + SLD_LOAD). Behind y −39.5 it runs into the existing floor opening under the controller. Floor left under the new part of the pocket: 0.65.
- Fitting it: before the PCB goes in, drop the slider into the back of the pocket (stem tip just inside the wall), slide it out until the block meets the front of the pocket, then fit the PCB. The power switch body under the PCB then sits right behind the block, so the slider can't slide back in. Its x travel is unchanged.
- Checks:
  - With the slider moved back 3.77 (stem tip 0.2 inside the wall), it is clear of the tray. Its only overlap is the power switch, which isn't fitted yet at that point.
  - In the working position, interference for Tray, Tray_L and Slider is 0.
  - Tray 37199.48 → 37168.77 (−30.7: 1.35 × 11 × 2.07 of floor, the rest is the opening), the same as calculated.
  - The tray STLs are closed. Re-exported and saved.
