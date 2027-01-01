# Build and development

The first standalone native game is available below; these original commands build the retained Granularity simulator.

## Windows x64 prerequisites

- Git and recursive submodules for GLFW, Dear ImGui, Imath and Alembic (all existing source URLs are absolute).
- Visual Studio 2022 Desktop development with C++, Windows SDK, CMake 3.29+, Ninja, Vulkan SDK with `glslc`, current GPU driver.
- NVIDIA: CUDA Toolkit 13.2, with `CUDA_PATH_V13_2` set for the supplied scripts. For AMD: AMD HIP SDK / ROCm for Windows 7+ and `HIP_PATH`, via the separate AMD build directory.

```powershell
git clone --recurse-submodules https://github.com/techrote/SCREEFALL.git
cd SCREEFALL
```

`build.bat` uses the stock local **SM 89** default. Use [the upstream release build commands](SOURCE.txt) for their tested multi-arch list (including SM 75), or configure a **fresh** single-architecture directory from a VS 2022 x64 Developer PowerShell on the GTX 1650 Super:

```powershell
cmake -S . -B build-sm75 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75
cmake --build build-sm75 --target sand-sim
.\build-sm75\bin\sand-sim.exe
```

Use explicit `-DCMAKE_CUDA_COMPILER` with the Toolkit's `nvcc.exe` if detection fails. For AMD, use `scripts\build-amd.bat` and see [SOURCE.txt](SOURCE.txt). The stock shader target uses Vulkan 1.3. The CUDA/NVIDIA and AMD paths have not yet been run for this SCREEFALL seed. To run donor regression targets, build all targets before `ctest --test-dir <build-dir> --output-on-failure`.

## Hourly continuation

**Active schedule roadmap:** [EPIC 002](SCREEFALL-EPIC-002.md) / [tracking issue #2](https://github.com/techrote/SCREEFALL/issues/2). Follow its staged completion, implementation and evidence protocol (not repeated historical route matrices).

One focused owner for one milestone; resume the same game branch, not a new design or duplicate worker. Verify the actual tree and last handoff before writing anything. Start from the roadmap, preserve original editor/source licensing, own only SCREEFALL in an isolated checkout, and publish scoped green or explicitly experimental source increments to one draft PR. Keep compiler-local output, private paths, and captures out of Git. If GPU access is busy, progress independently on input/game-state seams, authoring data, or focused CPU checks; no desktop takeover or cancelling other jobs. No unsupported performance claims. Update [the journal](SCREEFALL-JOURNAL.md), name tests run and what was not tested, and make the next reviewable milestone explicit.

## First playable native checkpoint: Slate Bowl

A separate **screefall-play.exe** uses the donor CUDA particle solver and a simple Win32/GDI isometric presentation. Space retracts the actual held-grain gate and begins the descent; after drop-in Space requests one hop (no key-repeat). Left/Right or A/D lean, Down/S brake, C switches overview/rider/plan views, P pauses, R resets, Escape exits. Losing focus clears all held actions and pauses. The board is a kinematic held-grain contact body; measured nearby powder support, velocity and density influence the stance and speed, not integrated contact forces or torque. A short left lean and a hop is one viable line, not a prescribed route. Use **1/F1** for Slate Bowl **2/F2** for Ridge Chute, or **3/F3** for Whiteout Cascade; changing course starts a fresh ready state. Both the original editor and its Vulkan build remain untouched.

In a VS x64 Developer PowerShell with the CUDA toolkit on PATH:

```powershell
cmake -S tests/screefall-native -B build-screefall -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75
cmake --build build-screefall
ctest --test-dir build-screefall --output-on-failure
.\build-screefall\screefall-play.exe
```

The standalone test and playable build do not require Vulkan or editor submodules. This checkpoint is CUDA-only; AMD and the original Vulkan renderer have not been qualified. The game window is compiled and its actual shared action handler and GDI renderer are verified offscreen, without foreground OS input. The same command-line entry can produce five native captures, without opening a window:

```powershell
Start-Process .\build-screefall\screefall-play.exe -ArgumentList '--witness', 'surf-proof' -WindowStyle Hidden -Wait
Get-Content surf-proof/witness.log
```

The native CTest cases exercise real CUDA. The viewer witness invokes the same key handler and render routine as the desktop window, including camera, focus-loss and reset, and writes BMPs. The witness is not an automated human-play score; it compares physical state and a deliberate feedback-disabled control.

## Ridge Chute — second playable native course

The longer 8.75 m descent has an actual lower powder chute and a pale raised pinned-grain shelf. Both lines require steering; the shelf is firmer and quicker, while the chute gives more sustained measured moving-powder interaction. Space also hops over local terrain transitions. There are opposing physical rock noses, a retracting gate, and pinned side/uphill retaining banks. The board remains kinematic with sampled powder feedback, not a force/torque-integrated body.

Run the native Ridge witness alone with `ctest --test-dir build-screefall -R native-ridge-view --output-on-failure`. It runs the shared normal keyboard handler and saves actual GDI images of both successful lines and an edge failure under `ridge-view-witness/`. It does not require a foreground desktop window.


## Whiteout Cascade - third native course

On 3/F3, a 13.15 m descent uses two physical held-grain gates and 7,185 live powder grains. Pass x=.35 to raise the lower cornice gate; the powder moves through the actual chute under CUDA gravity/contact, not a playback. A pale firm-ice strip has weaker edge response; compact rust scree has more grip and speed drag; the distinctions are explicit kinematic inputs on a pinned terrain, not claimed rigid-body force integration. Fast downhill line can hop and recover; slowing before the lower outlet and traversing into its powder exposes the board to measurable moving grains. The progress bar in this course uses the 95th percentile of actual actively downhill-moving powder. The downstream count includes the initially staged cornice.

Run `ctest --test-dir build-screefall -R native-whiteout-view --output-on-failure` for actual alternate lines, braked gate control, reset and original course switching. The same shared handler and actual renderer save five offscreen BMPs in whiteout-view-witness. No foreground GUI or Vulkan claim.


## Surf clock and cornice guidance

The amber overlay marks the real Whiteout board-trigger line and disappears after the lower gate releases. Teal ground marks identify the powder outlet region, not a mandatory route. Slow down with S/Down after the trigger to allow the snow to catch up; steer into the outlet or leave it for a fast finish. The live surf clock requires moving nearby powder AND a grounded moving board, while moving-contact time also counts a stopped board in flowing snow. It measures local grain samples, not a rigid-body force solver. Both counters pause/reset with the ride. The alternate intercept was verified through 98 surf ticks versus 22 for the fast descent. Both finished.

## Epic 002: Flow Carve checkpoint

Ordinary standalone launch selects Flow Carve. M switches to Reference (and resets the current course); the same three authored starts remain selectable. A/D or arrows rotate the actual held-grain board; W/Up flattens its edge to allow relative cross-slip, Q progressively straightens, S/Down brakes relative to the carrier, Space drops/hops. C is camera only, P pauses, R resets; focus loss clears all held and queued control state. Unlike the original controller, gravity is projected onto the analytic slope and horizontal momentum is integrated in two world axes; actual local powder supports/velocity provide bounded surface-relative friction/entrainment only on grounded support. This is **kinematic**, not solved return-force/torque; ground and landing estimates remain approximate, sampled at the previous native snapshot.

Native build commands remain the same. Targeted changed-profile qualification:

```powershell
ctest --test-dir build-screefall -R '^carve-motion-cpu$' --output-on-failure
ctest --test-dir build-screefall -R '^native-carve-view$' --output-on-failure
# one original shared-input receipt if changed shared state/input code:
ctest --test-dir build-screefall -R '^native-surf-view$' --output-on-failure
```

The pure CPU test checks bounded heading/edge-release/braking/gravity/air/carrier-relative response independently of CUDA. The new native witness uses the same actual GDI/shared key handler to select Flow Carve, rotate actual board grains with permanent IDs, flatten, launch, turn airborne, land, ride real moving powder and complete Slate; it also checks deliberate failure, focus/pause, reset/reference selection and the unmodified Ridge/Whiteout start counts. It saves actual rendered contact and finish frames; not OS-level or human input. All stages use fixed 60 Hz simulation turns; measure host step-call time (not GPU duration), snapshot/readback including any wait, sample time and the separately lagged solver-reported GPU time/awake count. Authored free/held stock and actual moving powder >0.5 m/s are distinct from lagged solver awake, not proxy FPS. No change to native kernels, stock density, procedural generation, renderer backend or material models.

## Whiteout XL

Select 4/F4. Amber line marks x=4.05 sensor, requiring at least 40 moving grains and prior second release. Native shared input and offscreen GDI test: `screefall-play.exe --xl-witness XLNativeFinal` (output logs and BMPs in specified directory); actual measured stock and solver timings, not FPS.

## Skimmer

K selects Skimmer or returns to Flow Carve at a reset boundary, M retains original controls. The actual compact collider has 21 grains vs 45 original, larger hop, lower drag, distinct slip/heading and candidate-position support from previous native snapshot. This is a bounded kinematic design. Run `screefall-play.exe --skimmer-witness SkimmerNative2` for aligned/crosswise counterexample, original geometry reset, and `screefall-play.exe --skimmer-powder-witness SkimmerPowder2` for actual moving-bed landing. Both produce logs and BMPs and use actual native CUDA, no OS foreground input. CPU suite is `screefall-motion-test.exe`.


## Black Needle — headwall / throat / runout

Select **5/F5**. In Flow Carve, you can brake and let the upper slab carry you; the secondary cornice waits for actual moving upstream stock, not the player's crossing. Cut through the lower throat/outlet or use the right firm shelf for a quick escape; hop the runout crest and recover. **K** lets you compare the Skimmer's compact body and less forgiving landing response. These are distinct physical-material/kinematic lines, not required routes. The closed upper gate and moving-flow interlock have a matched native control. 41,254 total grains / 16,194 movable powder, peak13,462 moving in measured slow run. The host and native timing measures are in the journal. Native **5/F5** test with no foreground:

```powershell
ctest --test-dir build-screefall -R '^native-needle-view$' --output-on-failure
# or screefall-play.exe --needle-witness NeedleWitness
```

Actual shared-action native witness and GDI render, not OS or human input. All previous courses are separate selectable starts. Native CUDA only, no public binary release.


## Twin Runner and Deep Sled

**J** cycles Twin Runner, Deep Sled and Flow Carve with reset; A/D, W, Q, S and Space remain common. HUD shows the actual native left/right sample counts; a one-sided moving bed reduces runner edge grip. Counts are approximate yaw-aligned proximity samples from a previous native snapshot, not continuous contact impulses. The wider sled footprint samples both halves of a broad native board and uses a slower yaw/larger drag profile. Focus, camera, pause, retry and five course selections are unchanged.

```powershell
ctest --test-dir build-screefall -R '^carve-motion-cpu$' --output-on-failure
ctest --test-dir build-screefall -R '^native-runners-view$' --output-on-failure
# or screefall-play.exe --runners-witness RunnersWitness
```

Native shared-handler GDI witness uses the same open-loop control times on Ridge Chute with actual CUDA particles, contrasting two board geometries and feedback-disabled runner. No OS foreground or human input. See exact evidence and caveats in the journal.


## Rift Crossing — native transfer witness

Select **6/F6**. Use Flow Carve, brake into the white moving stock, then turn toward the blue line after passing the right-hand reservoir gate; hop only when enough sideways momentum is present to cross the ridge. The alternate left line requires no hop. The white and blue support readouts count actual moving grains under the board's sampled footprint, not decorative markers; the carrier is bounded sampled flow, not a solved contact force. The HUD differentiates the armed sensor from the opened lower gate. Reset restores both stocks and closes both gates.

`ctest --test-dir build-screefall -R '^native-rift-view$' --output-on-failure` exercises actual CUDA, normal shared ride controls, and offscreen GDI captures of ready, airborne, lower-only moving support, and finish. The matching no-drop, alternate left and feedback-disabled arms test distinct behavior. No physical foreground input or native Vulkan claim.


## Crown Basin — convergence and delayed intercept

Select **7/F7**. **L** in Ready switches between the upper launch and the spatially separate lower shoulder starting point; no change while riding. **R** restores the selected physical start. Steer into the shared central trough; slow if you miss the current, and re-enter as the advancing material reaches you. HUD counts real moving white, blue and ochre higher-friction grit supports, independent of the renderer.

`ctest --test-dir build-screefall -R '^native-crown-view$' --output-on-failure` runs the exact native shared action and offscreen GDI witness with no-drop, upper direct, lower shoulder and feedback-disabled controls. It requires all material identities conserved, both moving fronts converging and reaching the runout, recorded mixed support, actual dry-to-carried recovery and a completed ride. No hardware input, public binary release or measured display FPS.

## Crown Stock Lab - native authored stock

Use **U/I** in Ready on Crown Basin; each cycles one native reservoir independently (13/18/0/4/8 rows: 608 grains per row). A reset or rig/launch change preserves the authored depths. Re-select Crown (7/F7) for defaults. Live edits are rejected; no runtime spawn or deletion during play. The same terrain, gate and board remain physical. A 0/0 dry control is intended to remove all native carrier support.

`ctest --test-dir build-screefall -R '^native-stock-view$' --output-on-failure` or `screefall-play.exe --stock-witness StockWitness` verifies actual native stock edits, maximum gate retention, unilateral current and carried rider, reset, shallow stock, live lock, empty control and offscreen GDI captures. Run GPU witnesses separately from other GPU-intensive work.

## Crown Course Workshop
F8 creates a copy of Crown's authored terrain and switches to Plan. F9 / [ move through thirty-six fields, PgUp/PgDn jumps between groups, +/- revises. Backspace and Enter undo/redo up to 24 valid edits while Ready, with exact native scene reconstruction; invalid/no-op edits preserve redo. New edits clear redo. R retains history, while a successful slot load or canonical-course switch clears it. The native workshop-history-view witness uses the ordinary action handler. The live course rebuilds only in Ready; a rejected value leaves the current course intact. Every edited hill changes both native pinned grain elevation and the board's terrain support function, the gate moves its actual held-grain grip, and each of the two hazards consists of 35 pinned native grains per row. The two stock depths are independently 0..18 rows; each side also has its own starting column and length within the 32-column stock bed. Each pad retains the actual native powder/grit phase mixture. Enable an alternate launch and set its X/Z; L selects it only in Ready. R retains edits, and selecting a built-in course restores the canonical definition. F12 cycles the three save slots (the first remains `crown-authored.course`, the others use -2 and -3 suffixes); F10 writes the selected file and F11 loads a validated file in Ready. No executable content is loaded, and an invalid/unknown-version/trailing-data file is rejected. New saves use format 6; original formats 1 and 2 retain their full-length stock and single launch defaults, format 3 retains the original shared sill, and format 4 retains its original full-width finish, and format 5 has the runnel disabled. The selected launch is saved; the staged write replaces the previous file only after successful serialization. This revision supports two hills, two non-overlapping rock hazards, two independent stock pads and two saved launches on a fixed base template, not arbitrary painting, gate chains or procedural generation.
`ctest --test-dir build-screefall -R '^native-author-view$' --output-on-failure` or `screefall-play.exe --author-witness AuthorWitness` exercises the actual shared controls and saves the versioned course to the witness directory, unloads/reloads it, verifies native geometry/phase identity, then releases the physical native stock and finishes an independently edited lower-shoulder descent with a dry missed intercept followed by real moving-powder recovery. The witness also captures ready and live GDI frames and requires nonzero real moving grains.

CPU-only production geometry contract (no solver or GPU execution): from repository root, `g++ -std=c++20 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -O2 src/screefall_course_test.cpp src/screefall.cpp -Wl,--gc-sections -o /tmp/scree-course-test && /tmp/scree-course-test`. The prepared `native-reservoir-view` CTest exercises actual Ready actions and native stock movement, but needs Windows CUDA qualification separately.

### Crown workshop split sill (V4, native-qualified authored example)

Copy the included `examples/crown-split-sill.course` to `crown-authored.course` in a disposable evaluator working directory and load with F11, or enable Split sill field 25, then set West sensor X (field 26, metres downstream) and West grain count (field 27, moving white grains in a 0.7 m strip). Use west stock depth zero as a negative control. With nonzero west stock, watch the west front reach the strip, and verify that the independent east sill reacts to measured motion, then observe blue release. Reload and reset should restore both closed sills, while V1–V3 files use the unchanged shared sill. Divider is pinned native basalt, not decorative geometry. Run `ctest --test-dir build-screefall -R '^native-split-sill-view$' --output-on-failure` (or `screefall-play.exe --split-sill-witness SplitSillWitness`) for the actual CUDA matched interlock, zero-west containment and alternate shoulder recovery. The primary test attempt wiped out; R then L in Ready starts an independently verified shoulder line, with 65 dry ticks then 189 recovered moving-contact ticks. The positive sill opens on actual previous sampled white grains, not a timer or rider position. The zero-west control never triggered and had one escaped blue grain, so this is not a perfectly impermeable gate at all depths. No human, Vulkan or display FPS claim.


### Authored finish aperture

The optional fields 28–30 enable the aperture, move its centre Z and adjust its half-width. Pinned basalt posts physically mark the opening; the crossing is scored using interpolation at the fixed finish plane, not an endpoint on the wrong side of the opening. The test classifies the board centre, rather than claiming a full rigid-body swept collision. Missing the opening is a distinct result and R restores the authored course. The supplied `examples/crown-finish-aperture.course` is an experimental offset aperture on a finite split-sill layout. Copy it to a selected slot file before loading. The targeted Windows/CUDA test is `native-finish-view`, covering actual shoulder surf and matched finish/miss runs, but still needs native execution.

### Diagonal runnel (V6)

Fields 31–36 control the runnel centre X/Z, signed lateral sweep, half-length, half-width and depression depth (0 = disabled). The same compact smooth terrain offset feeds the native pinned grain bed and gameplay ground function, not a visual-only trench. The sweep is the change in centre Z from midline to the downstream end (the upstream end is mirrored). The full footprint must fit within safe bounded interior terrain; all valid launch coordinates and the finish remain outside its footprint. The depression tapers to zero with zero slope at longitudinal and transverse boundaries. Ready-only plan guides show the actual centre and edges. This is a shape-authoring feature, not a claim of proven flow steering.

`examples/crown-diagonal-runnel.course` is an experimental authored split-stock course with a 6 m diagonal trench and offset finish. Copy to a selected slot file before F11. The CPU production scene test compares the same physical grain scene with and without the runnel and verifies legacy V5 exact geometry, stock and phase conservation, editor limits, and exact V6 reload. CUDA qualification: from the repository root, run `ctest --test-dir build-screefall -R '^native-runnel-view$' --output-on-failure` (or `build-screefall/screefall-play.exe --runnel-witness RunnelWitness`). The witness reads the actual V6 example from `examples/`, uses the normal F10/F11 path with isolated save slots and captures both ready/live/endpoint plan views. It compares the same held controls and exact 240-tick horizon for depth .30 m versus zero, both with the authored hazards and with both optional rock piles removed. Moving powder means vx > 0.5 m/s; five 0.8 m lateral bins and mean vz are recorded in +/-0.4 m x slices at x=4,7,10 m. Empty samples are logged with count zero. A separate actual recovery/crossing trial reports outcomes, not transport-causal evidence. DevRig SM75 native 27/27, CPU authoring 69/69 and motion 21/21. See the journal for measured differences and limitations; this is not a human ride-quality or solved body dynamics sign-off.

### Personal mountain passport and challenge witness

Run the targeted native GPU test: ctest --test-dir build-screefall -R native-challenge-view --output-on-failure. The same executable accepts --challenge-witness challenge-view-witness for offscreen GDI captures. It exercises real native physics and the shared action handler, not simulated scoring input. Ridge chute and shelf finish with silver and bronze respectively, Black Needle's measured moving-powder route earns gold; wipeout, paused/abandoned attempt, repeated terminal ticks, profile and course isolation, and exclusion of authored/stock/alternate free rides are checked. Press B at Ready/finish/failure to see the personal passport (35 course/rig combinations). Highest medal and fastest finish are retained independently. Ordinary launch loads `screefall-personal.records` from the working directory; each canonical finish writes a staged sibling and atomically replaces the file on successful serialization. The version 1 format identifies all seven stock courses and five rig slots; unknown, truncated, duplicate/out-of-order, contradictory, oversized and malformed input is refused without overwriting it. Corrupt/unreadable files leave session tracking available, while save failures retain memory. Use one running evaluator per working directory; no cross-process leaderboard/merge or tamper-proof scores. Never commit personal records. The same actual native challenge witness now also tests isolated save/reopen, invalid and failing destination controls, and the rendered passport; test outputs are separate from ordinary launch data.

### Eighth course, Whiteout Grand

Select **8** (not F8, which remains Crown authoring). The normal launcher uses all seven original stock courses and the added Grand free ride; its prior passport file remains seven courses by five rigs. Run the scoped hidden native verification with `screefall-play.exe --grand-witness <isolated-output-dir>` or CTest `native-grand-view` on the CUDA/GDI target. This exercises the actual common viewer actions and native simulation, 45 ready ticks with no drop, sequential measured gate opening, three material-support observations, finish, reset, and old Crown selection. No physical owner-input or Vulkan claim. `course-authoring-cpu` now includes deterministic Grand geometry, stock/gate identity, finite bounds and continuity checks.

### Native flow recovery

Run `screefall-play.exe --recovery-witness <isolated-output-dir>` or CTest `native-recovery-view` on Windows CUDA/GDI. The witness drives the existing Reference profile down a deliberately lost-and-rejoined Whiteout line, verifies finite stock, real sustained moving support, positive/negative vicinity samples, pause and retry isolation, then forces an actual course-bank wipeout and confirms the retained failure cause. GDI captures record the lost/rejoined and terminal states; they are not a human-input or Vulkan claim.

### Grand alternate apron and aerial transfer

Run the hidden scoped witness with `screefall-play.exe --grand-escape-witness <isolated-output-dir>`. This checks actual Ready L selection, reset and rejected mid-ride L, unchanged stock, sustained dry approach, native hop/landing and the full runout, without replaying unrelated courses.
