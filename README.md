# SCREEFALL

**Surf the avalanche.** A downhill board game set on a mountain that breaks loose under you. Cut across a moving powder face, bank through a rock chute, hop a ridgeline, then land on snow that may no longer be where you left it. Alternate between riding with the slide and escaping onto firmer ground.

**Status:** Seven selectable native surf courses: Slate Bowl, Ridge Chute, Whiteout Cascade, Whiteout XL, Black Needle, Rift Crossing and Crown Basin; Flow Carve, Skimmer, Twin Runner, Deep Sled and retained Reference profiles; supported hop/landing, live sampled powder feedback, three camera views, actual moving-powder surf/contact clocks and actual offscreen action-handler/renderer verification. Manual foreground play and Vulkan qualification remain outstanding. This repo preserves the Granularity-Hyper source history at `cbdf62260417525539e553c23d2a40378c68aca9`. The original Granularity simulation editor remains available separately. See the build guide for the new native ride target.

- **[Active epic: live avalanche surfing, rider roster and monumental descents](docs/SCREEFALL-EPIC-002.md)** · [tracking issue #2](https://github.com/techrote/SCREEFALL/issues/2)
- [Original game design and milestones](docs/SCREEFALL-ROADMAP.md)
- [Build and development guide](docs/SCREEFALL-BUILD.md)
- [Development journal](docs/SCREEFALL-JOURNAL.md)
- [Original Granularity README](docs/GRANULARITY-README.md) and [artist guide](docs/START.md)

## Flow Carve (new default on native launch)

Use **A/D** or arrows to turn the actual held-grain board, **W/Up** to flatten the edge for a sideslip, **Q** to straighten the heading gradually, **S/Down** to brake relative to the sampled support, and **Space** to drop/hop. The moving powder must actually support the board to entrain it; airborne movement retains acquired horizontal momentum rather than being pulled by distant grains. **M** explicitly resets the current course and switches between Flow Carve and the original Reference controls. **C** cycles camera without changing heading, **P** pauses, **R** retries. The new profile is still a bounded kinematic controller coupled to real native powder observations, not solved rigid-body/torque dynamics. The HUD distinguishes real total grains, authored movable stock and actually moving powder. Windows CUDA/GDI shared-input witness 18/18, pure motion 12/12 and applicable original Slate shared-input check 16/16; no foreground human input claim. See [build guide](docs/SCREEFALL-BUILD.md) for exact witness command and [journal](docs/SCREEFALL-JOURNAL.md) for evidence.

## Three native descents (Reference controls below)

Select 1 for Slate Bowl, 2 for Ridge Chute, or 3 for Whiteout Cascade. Slate: launch on a fixed rock shelf and carve into a sheet of real simulated snow. Hold A/D or the arrows to cross the fall line, brake with S/Down, Space to hop, C for overview/rider/plan views, P to pause, R to retry. Actual moving powder changes footing, drag and edge response; the board is still kinematic, not a solved snowboard rigid body. Catch a clear landing or wipe out and retry quickly. The snow must do something to the ride, and the ride must leave a visible wake. Whiteout adds a 13.15 m descent with two actual snow charges, a lower cornice released by the rider crossing the upper lip, ice and scree banks, and the choice of a quick hop-and-recover line or braking into the moving powder. The amber cornice trigger and teal outlet marks distinguish the intercept from a fast descent; the surf clock rewards actual nearby flowing grains only while the board is grounded and moving. Moving-contact time also counts a stationary board. No salvage objective or prerecorded avalanche.

Built on [Granularity by msa206](https://github.com/msa206/Granularity) via [Granularity-Hyper](https://github.com/techrote/Granularity-Hyper). See [GPL-3.0-only](LICENSE), [limited linking permission](LICENSING.md), [third-party notices](THIRD_PARTY.txt), and [CC0 examples](examples/CC0-1.0.txt).

## Whiteout XL

Press **4/F4** for 15,620 real powder grains and three physical cornices. The last opens when upstream moving powder triggers its sensor after the second release. Original three descents remain selectable. See the journal for native qualification and limitations.

## Skimmer experimental rider

**K** switches Flow Carve ↔ Skimmer (resets current course). A compact upturned 21-grain native board turns more quickly, slides more, hops higher and rewards aligned landings. Closing speed and sideways slip matter; a high-impact sideways touchdown can wipe out, while a straight landing on moving powder can recover. M retains Reference/Flow Carve. See build guide and native Ridge evidence.


## Black Needle — fifth handcrafted mountain

**5/F5**: 17.65 m from steep headwall to narrow basalt throat to wide runout, with 16,194 actual movable powder grains in two separate physical stockpiles. A measured upstream moving-grain threshold opens the second gate. Slow into the flowing material for real surf time, or steer onto the hard shelf to escape ahead of the snow. The Flow Carve intercept and compact Skimmer escape both finish in the native witness, but the latter earns no surf time. No scripted avalanche or player path. See [journal](docs/SCREEFALL-JOURNAL.md) for 19/19 focused native checks and honest kinematic limitations.


## Twin Runner and Deep Sled

Press **J** to cycle Twin Runner → Deep Sled → Flow Carve (each resets the selected course). Twin Runner uses two genuine nine-grain rails with a gap; it has a stronger lateral edge and responds to uneven sampled powder under the two rails. Deep Sled has 63 actual held grains, a wider solid footprint, a raised rim and a slower, broader turn. Use A/D, W, Q, S and Space as with Flow Carve. Both complete a matched native Ridge Chute line with real moving powder; the broader sled retained contact longer in that witness. These are optional kinematic control/geometry profiles, not solved rigid-body ski or sled suspension. K and M retain their prior profile switches.


## Rift Crossing — two physically distinct moving surges

**6/F6**: a 14.85 m mountain with 8,832 white upper powder grains and 5,720 blue lower powder grains, separated by a native rock ridge. Both powder stocks use the same material law; colour and solver material IDs distinguish their origin. The lower gate opens only when at least 40 actually moving white grains cross the upstream sensor, not because the board or a timer crosses a line. Slow the left flow, steer across the banked apron, hop the shallow crest after the blue gate, and reconnect to the blue flow. A left escape can finish without crossing. Grounded moving-support counts and actual carrier remain separate from visual powder. The ordinary shared controls and native GDI render witness verified both lines; owner play and solved board torque remain outstanding.


## Crown Basin — converging material fronts

**7/F7**: a 17.85 m main descent from paired native powder slabs into a broad common basin. White and blue are separate physical stocks; higher-friction ochre grit is a third real movable material within both slabs. Both powder fronts converge in the central trough; the board can sample both moving supports and grit. Use **L while READY** to switch to the lower shoulder intercept (not a mid-run teleport), then drop, steer toward the trough and let the avalanche reach you. The lower shoulder start permits a dry missed-intercept sequence followed by actual re-entry and a finish. **R** resets the chosen launch; **7/F7** selects the original Crown start again. See the [journal](docs/SCREEFALL-JOURNAL.md) for the 16/16 native witness and feedback-disabled control. Shared offscreen GDI/native actions, not human play or solved board dynamics.

### Crown Stock Lab

While **READY** on Crown (7/F7), press **U** for west or **I** for east to cycle each actual reservoir through 13 (canonical), 18, 0, 4 and 8 grain rows. This changes native solver stock, not an FX slider. Experiment with dry starts, unilateral flow and the maximum stock. **R**, **L** (launch) and the rig selectors retain the selected depths; selecting **7/F7** restores the canonical pair. Edits are locked during a ride. For a separate editable custom course, use the Crown Course Workshop below.

### Crown Course Workshop

Press **F8 while Ready** to create an editable Crown-template copy (canonical courses stay untouched). Plan view opens paused. **F9** advances the field, **[** moves to the previous field, **PgUp/PgDn** jumps between eleven groups and **+/-** changes the selected field. **Backspace/Enter** undo/redo up to 24 edits of the current draft (including launch and native stock), with exact geometry rebuilds while Ready. Loading a slot or selecting a canonical course starts new history; R retries without losing draft history. Fields include two independently placed terrain rises/depressions, release gate, rider starting coordinates, two pinned rock obstacles, both native reservoir depths, and independently positioned/length-limited finite stock pads. The two blue/cyan crosses mark hills and the two orange/red crosses mark hazards; amber dashed line marks the gate. The 36-field workshop also enables a second launch: **L** selects primary/alternate in Ready (never during a run). **F12** selects one of three save slots; **F10** saves and **F11** loads the selected slot while Ready (the first retains `crown-authored.course`). Optional finish aperture uses two pinned basalt posts and a checked crossing within the editable centre/width; missing it is a distinct failure. A finite diagonal runnel can be carved with its own centre, sweep, length, width and depth; its dashed green preview follows actual authored ground, and depth zero restores the untouched base. The native matched 240-tick V6 witness observed a changed downstream transverse flow distribution with and without the optional rock piles; both depth and flat shoulder trials recovered and finished. See the journal for measured contrasts, not a guaranteed handling improvement. Space drops in, R retries the edited course, 1-7 restores a built-in course. Optional Split sill adds a physical center divide and a separate east gate held until enough moving white west grains cross the adjustable sensor strip. The native witness verifies the east sill stays held when no west stock arrives. In the included edited example, the alternate shoulder actually finishes after a dry miss and re-entry into moving powder; the primary attempt can wipe out. The original shared sill is the default. The format is intentionally bounded and versioned, not procedural terrain generation or a freehand level editor. See [build guide](docs/SCREEFALL-BUILD.md) and [journal](docs/SCREEFALL-JOURNAL.md).

### Personal mountain passport

Stock course + standard launch + default Crown reservoirs earn separate records for each rig. Finish to earn bronze, accumulate one third of a second of real moving-powder surfing for silver, or accumulate 1.5 seconds including an uninterrupted 0.75-second chain for gold. The HUD keeps fastest finish, best total surf, best uninterrupted streak and highest medal independently. Ready/retry, pause and switching course/rig never farm an award. Authored drafts, modified stock and alternate launch remain free rides with their own attempt result but no canonical record. Press **B** while Ready or after a run to view the 8-course × 5-rig personal mountain passport. Highest medal and fastest finish are independent achievements; the selected pair also shows best surf and chain. Stock finishes are saved locally to versioned `screefall-personal.records` in the evaluator working directory, not to course files. B closes the passport; course/rig selection remains available. An unreadable or newer record file is preserved, and that session still tracks scores in memory. Version 2 adds Grand as the eighth row; existing version-1 files open with all 35 old records intact and five blank Grand entries, and migrate only after a normal ranked save. There is no online leaderboard or concurrent-session merge.

## Whiteout Grand — eighth handcrafted descent

**8** selects a continuous 25.25 m descent, from headwall through a traverse shelf and accelerating lower face to a wide runout. Real finite white, blue and golden stocks are held by three independent native curtains. Upper stock reaching the first strip opens the middle pocket; moving blue stock reaching the next strip opens the lower pocket. Neither secondary opening is keyed to the rider position or a timer. Use A/D, W, Q, S and Space with the original five profiles. A useful approach is to brake into the white avalanche, follow its middle blue transfer, then steer toward the golden runout; the arrows show actual sensor and gate locations. R retries all three stocks. **Grand’s standard launch is ranked** in the eighth passport row; the alternate apron remains a free ride; F8 still opens the Crown editor, not a Grand editor. Native witness: all three actual moving stocks supported the board during one full finish, with 287 surfing ticks; no solved rigid-body or player-handled claim. Earlier 1–7/F1–F7 courses remain selectable.

### Read the avalanche, recover the line

The lower HUD distinguishes moving support, a lost flow line, and a recovered entry. Once you have genuinely surfed a moving bed, steering onto firm ground for a sustained interval marks FLOW LOST. Nearby actual moving grains may suggest a front uphill/downhill/alongside; brake (S) to let the uphill front catch up, then steer toward it. The local sample is not a guaranteed safe route. Rejoining requires sustained native moving support, not simply brushing nearby particles. Wipeouts and missed finish apertures show the recorded cause; R retries without retaining the attempt's recovery count. Existing medals, controls and physics are unchanged.

**Grand alternate line:** L while READY toggles the central launch and right ice apron (z=+1.54 m); R retains the selected line, and 8 restores the central launch. The alternate physical course uses the same three finite native stocks, permits a dry approach before intercepting the avalanche and an ordinary Space hop through the blue transfer onto moving support. Steering across all three materials and reaching the runout are still player-controlled. See the journal for the native 12/12 demonstration.

### Emergency edge brace

Hold **E** on Flow Carve, Skimmer, Twin Runner or Deep Sled to set a firm recovery edge when drifting sideways toward a bank or outcrop. This is a speed-for-control trade: stronger board-relative lateral damping and additional bounded drag, but slower turning. E wins over W's released edge while held; S remains the full relative brake. The board still follows actual moving support, and the brace cannot create propulsion, rescue an airborne board or grant any score. Release E to resume normal control; pause, focus loss and resets clear it. Reference remains unchanged. See the journal for matched controller evidence; native avalanche qualification is pending.

### Learn from the last line

After a run (including a wipeout or deliberate mid-run retry), press R then G to overlay the previous actual board line. Grey marks firm/non-surfing travel, teal actual moving-powder surfing and violet airborne travel. The X marks a finish, wipeout or the retry point; the legend names the actual outcome. G hides the overlay. The previous line remains visible through repeated R while Ready, but changing course, rig, launch, stock or draft clears it. The trace is bounded and session-only; it is not a prediction of the moving avalanche, does not control the next ride, and never changes scores.
