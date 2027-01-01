# SCREEFALL — LIVE AVALANCHE SURFING EPIC 002

**Disposition:** Active creative-development roadmap for cumulative draft [PR #1](https://github.com/techrote/SCREEFALL/pull/1), tracked in [Issue #2](https://github.com/techrote/SCREEFALL/issues/2). Owner decisions recorded 30 December 2026. This document supersedes the small-prototype priorities of [the original roadmap](SCREEFALL-ROADMAP.md), not its useful implementation history, baseline evidence or constraints on admission. All stage checkboxes start open; this is a specification, not delivered work.

## 1. North star and owner decisions

**The mountain is the surf break.** Fluid-surfing first: the ride is the moving avalanche itself. Read its evolving face, choose an intercept, carve with and across it, gain and lose momentum through real changing contact, transfer to another surge, land on heaps that are still moving, escape burial, and finish intact. Speed runs and trick challenges are secondary modes, not the defining mechanic. A clean quick route on a fixed shelf can remain valid, but must not be the only viable or rewarding route.

- Mechanics, impressiveness, high energy, complex physical interactions and actual active object count/volume are the development priority. Preserve the present low-cost GDI path as the usable native presentation; graphics improvements are secondary to legibility and input. CPU rendering or comparative renderer separation can be a later measured experiment, not a diversion.
- Explore many distinct rider types and controls; the baseline snowboard is the starting point rather than a binding design. Select the most satisfying reliable archetypes by actual native behavior and play, not speculative feature lists.
- Handcraft genuinely large and varied slopes first; derive procedural generation afterward from proven terrain, stock and release patterns.
- Reference the owner's WebSurf control/kinematic movement work for expressive momentum and contact; do not replace native granular dynamics with WebSurf's static ramp geometry.
- Prefer convincing, responsive and fun over perfect but expensive simulation. Never describe game-side contact approximations as a proven force-integrated body or claim that visual-only particles affect gameplay.

### Ten outcome pillars

1. Massive living avalanches (real staged releases, large native active counts).
2. Actual moving powder supports and transports the rider.
3. Expressive carve, drift, braking, hop, pitch/attitude and recovery.
4. Differentiated powder, sticky snow, dry scree, ice and fixed support.
5. Real cascades and observable secondary stock release.
6. Big air and landings on changing surfaces.
7. Monumental, connected, multi-zone handcrafted mountains with meaningful alternate lines.
8. Physical risk and recovery, burial, sliding and restart.
9. Physical-state derived performance, tricks and flow, not trigger-only rewards.
10. Editable and eventually procedural avalanche sandbox.

### Implementation status (18:57 wake)

Initial Stage 0/1 increment implemented: Flow Carve selectable vs Reference, actual board yaw, support-relative slip/brake, flat/straighten controls, finite native stock/timing observations. CPU 12/12, native changed control/GDI 18/18; one directly affected Reference shared-handler witness 16/16. See [dated journal](SCREEFALL-JOURNAL.md#epic-002-stage-01--flow-carve-native-first-increment-1857-wake-30-dec). Stage boxes remain open until their complete acceptance requirements, including useful owner feedback or honest limitations. Next practical Stage 2/3 dependency is genuinely larger native stock with meaningful carrier intercept, better support/landing observation and scale measurement, not another unchanged Slate route.

## 2. Preserve and understand the baseline

Source-pinned checkpoint before this plan: `4898aa4621b98fdc44717dfc59db1ac7b374fc9d` on branch `dot/slate-bowl-native`. Granularity-Hyper donor `cbdf62260417525539e553c23d2a40378c68aca9` (Granularity 0.3.5 lineage). The retained Windows evaluator is the SM75 CUDA/GDI build, not a native Vulkan product or AMD qualification.

| Baseline | Verified at earlier source checkpoints | Important limitations |
| --- | --- | --- |
| Slate Bowl | 2,544 actual powder grains; 7,777 total in later fixture; closed vs open gate control and board-present vs absent native grain displacement; a steer/hop/landing line succeeded, feedback-disabled comparable line wiped out. | Powder uses `Model::Standard`; no integrated board contact force/torque. |
| Ridge Chute | 8.75 m descent, 3,078 powder grains, real two-line route with distinct local grain and flow distributions; both lines finished. | Sampled kinematic response; native GPU witnesses, not owner-handled sessions. |
| Whiteout Cascade | 13.15 m, 7,185 powder grains, two real staged stocks; fast 209 tick / 22 surf tick and intercept 406 tick / 98 surf tick lines; 110 moving-contact ticks on intercept; final changed viewer checks 3/3 and specific witness 17/17. | Second release is rider-position triggered, not a snow-to-snow cascade; all three courses remain kinematic. |

Evidence is from [the native journal](SCREEFALL-JOURNAL.md) and [build guide](SCREEFALL-BUILD.md). Those are historical measured results, not timing promises for future builds. All three levels must stay selectable, usable, resettable and available as reference baselines even if a new mode is preferred. Preserve the original editor, Blender path, source history, CUDA/HIP facilities and license notices. Do not spend subsequent wakes re-proving those paths unless changed behavior actually calls for it.

### Actual architecture at the starting checkpoint

- `src/screefall.cpp`: authored analytic banked terrain plus physical pinned grains, gates and board. `makeScene` creates stock; the 45-grain flat board is attached to a grip. `Ride::advance` advances a fixed 60 Hz game step, 12 native substeps for existing scenes, with capped scalar downhill speed/lateral response and a separate vertical hop state. `p.sleeping=false`; do not confuse fixed/pinned stock or visible particles with live active simulated powder.
- `Ride::sample` uses the real previous snapshot: it scans powder to count stock and mean downhill travel, samples nearby powder velocity and local count, and takes a bounded upper quartile of eligible grain support heights rather than one stray grain. It currently makes a whole-world snapshot with `sim_.snapshot(particles_,true)` after each step. Flow affects board motion by a bounded game-side correction, not a force solver.
- `src/screefall.h`: current `Input {steer, brake, hop}`, `Frame` speed/lateral/support/flow/drift/edge/vertical/airborne etc.; `Ride` is an isolated game entry with explicit ready/riding/finished/wipeout states. Existing viewer input, camera and witness routine are shared in `src/screefall_view.cpp`.
- `src/sim.h`, `src/colliders.cuh`, `src/work.cuh`: audit actual collider/held-grain feedback and timing before promising coupled response. Donor exposes per-collider accumulated linear reaction impulses. The current grip is not thereby a verified moving mesh collider and a linear impulse is not a torque solver.
- The current surf-time metric in the viewer observes advancing native ticks, grounded board, more than 8 nearby powder grains, mean downhill flow >0.5 m/s and board speed >0.35 m/s; moving-contact permits a stopped board. Keep historical metric/threshold identity for reference builds. Improve new-mode metrics by explicit versioning when appropriate; never lower a threshold merely to make a planned run pass.
- Qualification available: standalone `tests/screefall-native/CMakeLists.txt`, `src/screefall_witness.cpp`, the actual offscreen viewer witnesses (not human input), CUDA SM75 on DevRig GTX1650 Super. Stock historical renderer/editor unaffected; no manual foreground/Vulkan/AMD claim.

## 3. WebSurf reference, not a drop-in backend

Read the owner's actual [WebSurf repository at `122bf49d5dab8577b4aa04b04a944472b9c63673`](https://github.com/techrote/websurf/tree/122bf49d5dab8577b4aa04b04a944472b9c63673), the admitted main source. The relevant implementation is JavaScript fixed-tick explicit player motion and swept geometric contact, not particle physics; inspect code and movement tests, not environmental effects.

| Provenance | Practical idea to investigate for SCREEFALL |
| --- | --- |
| [`settings.mjs`](https://github.com/techrote/websurf/blob/122bf49d5dab8577b4aa04b04a944472b9c63673/settings.mjs), [`game.mjs`](https://github.com/techrote/websurf/blob/122bf49d5dab8577b4aa04b04a944472b9c63673/game.mjs) | Rebindable forward/back/strafe/jump and mouse yaw/pitch; the original surf movement uses lateral input plus looking direction. Translate to optional board-relative heading/lean and independent camera, with honest held/fresh edges and duplicate-free focus handling. Keep current keyboard controls usable. Third-person pointer movement is not an FPS pointer-lock transplant. |
| [`physics.mjs`](https://github.com/techrote/websurf/blob/122bf49d5dab8577b4aa04b04a944472b9c63673/physics.mjs) | Projected wish-direction acceleration adds remaining cap along the desired heading, not a blanket total-speed clamp. Tangential momentum survives inward normal clipping. Test comparable rider-relative and surface-relative concepts against native grain flow and actual course geometry; use physical units and appropriate acceleration budgets, not WebSurf game-unit constants. |
| [`simulation.mjs`](https://github.com/techrote/websurf/blob/122bf49d5dab8577b4aa04b04a944472b9c63673/simulation.mjs), [movement contract](https://github.com/techrote/websurf/blob/122bf49d5dab8577b4aa04b04a944472b9c63673/docs/evidence/movement-contract.md) | Stock WebSurf uses 66/100 Hz fixed ticks, split-step gravity, support-relative ground friction, moving-carrier velocity, finite ramp exit and bounded contact projection. In SCREEFALL measured moving support is noisy, nonrigid and may vanish. Prefer contact states and bounded correction; do not add local flow a second time on jump or keep following a departed support. Keep the SCREEFALL fixed-tick game/solver contract, rather than copying rate-specific replays, box-pad geometry or hardcoded air caps. |
| [`movement-profile.mjs`](https://github.com/techrote/websurf/blob/122bf49d5dab8577b4aa04b04a944472b9c63673/movement-profile.mjs), [`movement-feedback.mjs`](https://github.com/techrote/websurf/blob/122bf49d5dab8577b4aa04b04a944472b9c63673/movement-feedback.mjs) | Versioned movement settings, isolated view of gain/loss/contact/event state. Apply profile changes at intentional ride/reset boundaries and keep telemetry read-only. Distinguish board actual movement, grounded moving mass and airborne transfer. |

The inspected WebSurf main metadata exposes no repository-level license; only separate vendor notices exist in its tree. The owner's request allows reference/inspiration. Do not copy WebSurf source, proprietary assets, archived courses or external vendor files directly unless particular rights compatible with SCREEFALL's GPL-3.0-only and limited linking permission are established; implement new native C++ logic from the behavioral requirements and document provenance. No modification of WebSurf itself. Its browser replay and qualification claims do not transfer to a granular native system.

## 4. Stage plan: work through milestones to completion

Stages express acceptance order, not a ban on parallel preparation or useful prototypes. Scale and handling are an iterative loop. Keep working candidates selectable; if an experiment is worse, document why and retain the last playable mode. Do not make the whole game wait for full two-way torque integration where a good bounded controller demonstrably works.

### Stage 0 — Baseline, physical observations and player-facing contract

- [ ] Confirm the live #1 head, exact known reference build and intended supported Windows NVIDIA target. Use source-level current dimensions/materials; record historical evidence rather than blindly rerun each completed route.
- [ ] Create a minimal versioned movement/profile and scene identity seam that allows a new mode beside Classic/reference. Separate camera orientation from physical heading, held input from edge actions, state changes from presentation. Pause/focus loss/reset must not leave stale inputs.
- [ ] Instrument native stock and actual active (as API permits), fixed vs movable, solver step, snapshot/readback/sample, frame time, VRAM where actually available, and state. Count fallback/late sample cases honestly. Save a concise portable reference receipt and identify changed hot paths.
- [ ] Start from an ordinary ready shelf and inspect how a real player reads controls, surf contact, speed, direction, recovery. If foreground play is not available, use the genuine shared handler for scoped evidence and mark actual hands-on as unverified.
- **Exit:** reference levels remain playable; ordinary default launch still works, with source identity, reset behavior and truthful observables. Choose the next concrete handling or scaling obstacle, not more generic instrument work.

### Stage 1 — Expressive surfing controls (without rewriting the engine)

- [ ] Add a physically legible movement profile: heading/lean or wish direction, carve left/right, edge release/slip, drift, deliberate brake, hop and controlled airborne attitude. Support existing A/D or arrows, S/Down and Space baseline; explore optional mouse-look/WASD steering and controller-friendly analog inputs, with discoverable remaps as useful.
- [ ] Replace or extend scalar speed/lateral representation only as needed for expressive tangential velocity. Test gravity projected onto actual support grade, momentum carry across an edge, diminishing acceleration along already-fast heading, capped projection of contact-relative velocity and clean detach. Avoid blanket speed caps unless specific safety/handling evidence warrants a bound.
- [ ] Distinguish support/air/stall/edge catch/wipeout states and use them to drive rider controls and response. Held-hop must not repeatedly launch in air. A landing on a moving bank should not cause double acceleration, jittery attachment or fictitious invisible support after the bank moves away.
- [ ] Add actual readable state indicators and easy controls (e.g. drop-in/edge/hop/readout) rather than status text or graphics doing the work of simulation. Use intentional bounded acceleration, not a scripted victory rail.
- **Exit:** one reference-mode continuity check, a native new-control slice with distinct viable surf line and a failure/recovery contrast, ordinary reset, and hands-on input feel if available. Contact/velocity traces show physical differences; a numerical success alone is not sufficient to conclude the game feels good.

### Stage 2 — Make the actual powder carry and resist the board

- [ ] Inspect native contact interfaces, ensure the board geometry truly displaces grains, and qualify returned linear impulses only where the actual moving collider implementation makes them valid. Do not reuse an unrelated collider's impulse, infer torque, or count a visual wake as interaction.
- [ ] Improve local sample weights, support slope/normal, coherent flow and relative speed estimate. Consider local neighborhood bins/query to avoid scanning full world for each aspect. Bounded feedback can be excellent: use measured support heights and velocity of actual nearby particles, retain a credible lower bound based on physical fixed terrain, make stale-sample behavior explicit.
- [ ] Distinguish riding a progressing coherent mass vs scraping dry fixed rock, riding near a static pile, sliding sideways, sinking/edge burial, and losing contact. Permit powder-relative acceleration/drag, lateral swirl or slide and physically meaningful recoverable wobble. Ground actuation should not continue as if airborne board were coupled to changing flow.
- [ ] Investigate limited impulse-based correction at the explicit solver step only if it improves motion. Compare with baseline sampled model, feedback-off, board-absent native state and same stock release. Isolate static solid contact and forward/lateral impulses; two-way effects are optional, not a gate to delivering satisfying gameplay.
- **Exit:** believable moving-stock line can actually stay with the front, a deliberate delayed arrival can catch it, and still/uncoupled controls do not receive fictitious surf credit or velocity. Real board/powder interaction and material conservation observable; distinguish measured kinematic feedback from force-backed models.

### Stage 3 — Native high-energy stock and scalable avalanche chemistry/mechanics

- [ ] Build a dedicated configurable larger staging basin, retaining the reference slopes. Use real physical retained piles/gates, varied slope grade, channels and meaningful stock volume. Release actual stock by support failure or authored gate; no precomputed shower or animation. Evaluate a complex native cascade where a moving mass physically strikes/undermines/loads another stock or support. If relationship is driven by an explicit game gate reading measured contact, label it; distinguish from emergent constitutive break.
- [ ] Compare suitable real Snow/Standard (and possibly Mud or relevant existing material) models and friction/cohesion/compaction on matching slope/stock. Grounded support should reflect actual material selection, not color labels only. Ice/hard rock may remain fixed surface properties. Choose fun behavior with evidence.
- [ ] Increase moving stock progressively, initially tens of thousands, then hundreds of thousands and beyond where measured target hardware, solver behavior and responsiveness allow. A large count isn't a claim of feasibility or a required arbitrary frame rate; record actual simultaneously movable and active grains separately from pinned terrain and visual objects. Scale geometry/stock dimensions and grain spacing responsibly. No hidden particle removal, lower active volume or forced sleep merely for attractive performance numbers.
- [ ] Profile solve vs full snapshot/readback vs CPU neighborhood/sample vs GDI frame. Current `Ride::advance` reads the world and `Ride::sample` scans it: prioritize measured expensive areas, e.g. compact real contact query/reduction or snapshot cadence with explicit freshness/latency and stable state contract. Avoid synchronized per-grain host readback merely to draw every grain. Decouple display sample cadence from fixed-step gameplay only where the measured timing/contact remains credible.
- [ ] Keep present low-overhead rendering; scalable particle culling/LOD, visible stock and contact cues are reasonable when actual physics is unchanged. Keep both the full ground/board collision state and counters authoritative. Cheap CPU rendering experimentation, shader work or rebuilding Vulkan can be later work, not the success criterion.
- **Exit:** a noticeably bigger live avalanche and meaningful actual avalanche interaction/cascade is playable and restartable. Provide comparative stock volumes, peak simultaneous activity, native measurements and one representative large scene result on available hardware, plus an explicit bottleneck/tradeoff; no fake performance or invented active counts.

### Stage 4 — Rider roster and weapon-free physical personality

Start with one excellent board. Explore several archetypes in the same real stock challenge; choose usable variants by feel, evidence and meaningful differences. Names are provisional working labels, not a mandatory final roster.

| Candidate | Distinct physical idea / control question | Evidence to keep |
| --- | --- | --- |
| Flowboard | Standard balanced snow surfer, precise edge/lean and momentum retention | Real support/flow, recoverable scrape, carve and hop |
| Twin-Runner | Two narrow contacts, differential edge and grip, directional crossover | Relative slip/grip and sidehill control, not just cosmetic skis |
| Deep-Powder Sled | Broad floaty footprint, weight shift, slower/wider turns and catch response | Contact area, burial/support, momentum carrying on deep stock |
| Skimmer | Light compact fast board, less drag, unstable landings | Big-air and landing behavior; genuinely different control feel |
| Burst Rider | Limited player-directed assist/boost, higher energy transfer and risk | Tunable energy and actual effects, not invisible pull toward finish; retain clear unpowered mode |
| Experimental freeform | Unusual geometry, multi-contact or rocker behavior using the native system | One hypothesis at a time; archive weak prototypes rather than shipping repetitive clones |

- [ ] Parameterize body/contact geometry and bounded movement/profile values where justified. Distinct profiles are coupled to actual shape/support/drag experiments when available. Avoid universal rigid-body claim for held/grip-driven bodies.
- [ ] Give common intuitive controls and only genuinely needed overrides, an easy selection UI and clear state/variant identity. Avoid steering-by-UI-tuning during every run.
- **Exit:** deliberately explored a broad roster with provenance and retained distinct playable experiments; select a substantial, genuinely different set rather than treating all six hypotheses as compulsory product features. Check one carefully matched comparative slice per design decision plus representative hands-on feedback when available. No repetitive full-route matrices.

### Stage 5 — Handcrafted monumental mountains: the main game

Do not begin procedural generation yet. Author coherent, continuous start-to-finish places with real slope geometry, abundant moving stock, cues and alternative lines. Choose modular reusable terrain/stock recipes without repeating interchangeable tiny bowls. First expanded playable descent should include a complete intervention cycle, not just a spectacular screenshot.

Proposed distinct mountain families (adapt based on play and performance):
- **Black Needle:** very steep headwall, powder slab breaking behind rider, narrow dark rock throat, wide runout with avalanche catching the slower line.
- **Rift Crossing:** two offset avalanche lanes divided by a rocky ridge; hop across a moving crest, regain contact with a second surge. Distinct hard shelf escape line.
- **Crown Basin:** layered stock behind physical boundaries, one cascade reaches another unstable bank; debris and mixed snow/scree alter terrain near the outlet. Dynamic consequences and a route that survives missed intercept.
- **Whiteout Grand:** reuse successful dual-release Whiteout patterns, greatly expanded into linked mountain sectors with staggered snow fronts, long sustained surfing and a genuinely different return/runout. Preserve existing Whiteout selectable separately, no silent replacement.

- [ ] Start shelf → deliberate drop → moving front readable → meaningful source of sustained flow → crest/edge/transfer or safe escape → intact finish or recoverable failure → rapid retry. Avoid authored path scripting, hidden mandatory speed sequence, arbitrary timer or empty giant area with the same small particle pile.
- [ ] Build actual physical material placement, grade transitions, boulder pinch, broken ridges, release-support objects and large catch basins. Entire mountains can have pinned terrain where it makes sense; dynamic stock must be truly movable. Use independent local native tests to establish genuinely meaningful events.
- [ ] Plan varied scales: one monumental first scene; several increasingly distinct authored scenes; measure playable native stock and look/feel before scaling again. No fixed count promise and no procedural remix until these establish useful patterns.
- **Exit:** a coherent playable handcrafted collection with meaningful multi-zone runs and stand-out real avalanche events. At least one long native descent has genuinely sustained moving-mass surf, separate escape line, big air/landing and physical recovery risk. Owner gets a portable version for evaluation before the collection grows aimlessly.

### Stage 6 — Player challenge loops, honest scores, risk and recovery

- [ ] Expand free surf (the main fantasy), optional intact survival/route completion, flow/time/trick challenges based on real moving contact, momentum transitions, landings and actual measured board state. A stationary board in moving snow contributes contact, not surf; no success awarded from art, presence triggers alone or an elapsed timer.
- [ ] Make loss of support, burial/stall, edge failure, outcrop collision and late release readable. Give responsive bounded recovery actions, alternate lines, meaningful mistakes and clean immediate retry. Checkpoints may safely reset to a named authored state until whole native scene continuation snapshots are proven; do not label teleports as physical recovery.
- [ ] Version course/physics/score identity where needed; archive baseline times and scope practice or assisted resets honestly, no forced leaderboard or replay system. Only implement input replay if physically robust on exact same source/seed/hardware. User wants mechanics, not a distracting competitive infrastructure epic.
- **Exit:** free-surf and a small set of genuinely distinct challenge modes are discoverable. A native success and a real failure/recovery case demonstrate differentiating conditions; the user can play without memorizing a lengthy manual.

### Stage 7 — Authoring and procedural mountains (only after craft works)

- [ ] Extract an editable data-driven layout/recipe format: terrain cross sections, fixed surfaces, stock position/volume/material, gates and release conditions, rider/start/finish, support, optional landmarks and challenge identity. Make reset and save/reopen reproduce intended conditions. Include ordinary player-facing settings, author-facing knobs and a small library of validated motifs.
- [ ] Build an authoring sandbox that can stage new real avalanche stock, shape slopes, experiment with launch/drop/release conditions and choose board variants. Save recipes and provenance, not a fake physics replay. User may do their own routes; no path forcing.
- [ ] After authored mountain review, derive a seeded modular procedural remix from motifs that work: slope-grade profiles, chute geometry, ridge transfer, converging surges, catch/runout. Validate actual spawn/support/clearance/stock boundaries, playable flow for a representative sample and meaningful variety. Reject failures explicitly, don't automate victory; seed identity and experiment settings belong to the saved start.
- **Exit:** editable, saved mountain experiments and procedural output are useful, visibly varied, native-playable and grounded in authored mechanical patterns. Procedural variation isn't a replacement for the crafted collection.

### Stage 8 — Complete and hand back

- [ ] Resolve blockers that affect real operation, controls, reset, progression, reliable native execution and scaling. Maintain cheap renderer, real physical state and original editor. Do not chase marginal performance or add unrelated features indefinitely once experience is coherent.
- [ ] Produce an exactly sourced portable Windows evaluator at a runnable checkpoint, bundled launch instructions, selected reference/new levels and roster, safe restart, source and license provenance. Verify extracted launch, gameplay controls, representative actual native runs and changed features. Baseline SM75 DevRig measurement; main TITAN RTX only under explicit owner/session permission and never seize foreground.
- [ ] Final evidence distinguishes compilation, CPU unit tests, real CUDA simulation, actual GDI render/offscreen action witness, injected OS input and real human play. Vulkan/AMD and full donor unrelated coverage must be unambiguously marked tested or not; hosted CI cannot qualify GPU behavior unless it actually runs that backend. Do not dispatch repeated full CI for unchanged paths.
- [ ] Summarize delivered stages, experiments rejected and known limits, next optional work (if any) and an explicit merge-ready assessment. Publication to the existing draft PR is allowed; do not merge, mark ready, release/deploy or publish raw private captures/saves automatically.
- **Exit/stop condition:** all essential stages honestly delivered and useful playable authored + procedural + roster result handed back, or owner changes direction. No endless incremental filler/route checks.

## 5. Scheduled implementation and evidence protocol

1. Start every wake with exact current remote #1 head, this roadmap and latest journal. Current baseline identity is informative, not a reset target. Look for active reservation or worker; do not duplicate or overwrite active or completed work. Preserve selectable old reference levels and working checkpoint.
2. One real internal implementor per productive hourly wake; only use a focused pair when independently valuable, separate file/scene ownership and no competing hardware tasks. No visible Codex/ChatGPT Work tasks, recursive delegation or additional schedule noise. Continue across wakes when implementation remains in progress.
3. Pick largest coherent unfinished stage increment; reason from actual current code, details and constraints, then author/implement/test it. GPU unavailable is not a reason to stop: work off-GPU on input/state, data authoring, targeted CPU tests or source/publishing handoff while respecting owner focus, shared GPU lease and separate workspace. Do not inspect unrelated live windows or interrupt other jobs.
4. Test changed behavior with a representative native success and meaningful negative/control, actual readback or screenshot where useful; avoid repetitive route matrices, constant polling, unrelated regressions and manufactured numeric quotas. Visual-only particles, scripts and render-only proof do not count as active physics or gameplay. Report relevant actual sample age/readback latency and physics assumptions; profile real target hardware without fictitious performance guarantees.
5. Use ordinary documented build (native CUDA target from [build guide](SCREEFALL-BUILD.md)), current isolated target/toolchain; pin source branch and actual native executable. Preserve licenses. Do not use owner foreground or other host without requested permission. Use existing shared GPU/capture coordination only for necessary native GPU time.
6. Git-first scoped reviewable incremental commits, current live draft, ordinary fast-forward (no force), verify resulting ref and exact changed artifacts. No unrelated branch changes, private raw captures/saves, keys, logs, bulky caches, binaries unless separately authorized release/private delivery.
7. Update the [journal](SCREEFALL-JOURNAL.md) and stage tracking issue with exact revision, relevant changed paths, new playable capabilities, commands/evidence, limitations, one useful next unfinished stage. If blocked, record exact verified blocker and parallel useful work; do not stall for an irrelevant issue. Mark only demonstrated milestones complete; no misleading progress claim.
8. Notify owner only on meaningful playable milestones, coherent new mechanics, useful measured findings or actual actionable blocker. Don't fill hours with status chatter. Keep going until fully complete and hand back to owner with clear summary rather than silently running forever.

### Compact receipt template

- Source SHA, selected stage, touched files/scene IDs, parent baseline and executable identity.
- Hypothesis, actual implementation, how to play (controls, selectable scene/variant), result observed.
- Real native input mode/stock/pinned/mobile/active counts, materials/release conditions, exact comparison and relevant solver/readback/renderer timings, hardware/settings, no guessed FPS.
- Focused tests run and outcomes, actual screenshot/native/human evidence distinguished, known limits and failure/recovery behavior.
- Preserved baseline state; publication commit and draft link; next unfinished stage and concrete work needed.

### 19:57 checkpoint

Stage 3 first scale variant Whiteout XL: 15,620 powder and peak 9,845 actually moving; real measured release interlock, 12/12 native and 12/12 CPU, negative wall strike and reset evidence. Not the monumental mountain or a complete scale curve yet. Next focus support/landing and distinct rider archetype; see journal for exact evidence.

### 20:57 checkpoint

Stage 2/4 first different rider Skimmer verified with real 21-grain geometry and candidate-position support/landing classification. CPU15/15, native aligned+crosswise12/12, actual moving-bed landing3/3. Retains Flow Carve and Reference and all authored courses. Sampled contact still not continuous solver force. Next aim distinct monumental mountain (Stage 5) plus real stock and current variants, avoid repeating earlier routes. Detailed journal contains exact native evidence.


### 21:57 checkpoint — first monumental Black Needle

Fifth selectable handcrafted course (5/F5): true native headwall, constrained throat and widened runout at 17.65 m, 41,254 total particles / 16,194 movable powder. Flow Carve final t550 with 352 moving surf ticks, 168 throat contact ticks, 31 runout surf ticks, recovered hop, peak13,462 moving powder. Measured upstream flow opens secondary gate t110; fast Skimmer escape t206 with zero surf. 19/19 native and 15/15 CPU. Prior four descents retained; actual widened held gate retains >99.99% stock in no-drop control. Continue distinct board/contact roster and additional crafted mountain motifs, not procedural yet, no human play claim.


### 22:57 checkpoint — two additional native rider archetypes

Stage 4 now has five selectable profiles (Reference, Flow Carve, Skimmer, Twin Runner, Deep Sled). Twin Runner uses two actual nine-grain rails and yaw-aligned per-rail sampled support; Deep Sled uses 63 held grains with a broader contiguous footprint. Both complete the same timed-input Ridge descent with real moving powder. Native 25/25, motion CPU21/21. At t138 matched steer yields 0.313/0.183 rad heading; runner sees actual asymmetric support and its grip factor falls to 0.60, sled samples peak156 vs125 support grains and logs 60 vs39 moving-powder surf ticks. Native stock3,078 retained, feedback-disabled control gets no sampled carrier and a different t240 position. Not an integrated force solver or owner feel qualification. Next Stage 5 distinct handcrafted Rift Crossing mountain with actual separated surges and a meaningful cross/transfer line before procedural; explore further roster only where it addresses gameplay.


### 23:57 checkpoint — second monumental motif, Rift Crossing

Sixth selectable native course (6/F6): 14.85 m between offset white and blue avalanche lanes with a real longitudinal ridge and banked crossover apron. 36,937 solver particles, 14,552 native movable powder (8,832 upper white / 5,720 lower blue); actual peak 12,691 moving. The upper stock alone reaches the material sensor and opens the second gate at t116. Flow Carve takes off t249, crosses the ridge above real terrain t271, lands far side t296 and finishes t387 with 92 moving lower support ticks, including 60 lower-only carrier ticks. A separately steerable left line finishes t298 with no blue support/hop; feedback-disabled arm has zero carrier. 17/17 native, prior runner check 25/25, motion CPU 21/21. See journal for earlier failed route/crest variants and actual timings. Staged sample-based kinematic model, no force integration or foreground human assessment. Keep all five earlier descents and profiles selectable; Stage 5 still needs other distinctive crafted mountain motifs before procedural. Next Crown Basin (converging independent avalanches/mixed native debris and a recoverable missed intercept), not another Rift route sweep.


### 00:57 checkpoint — Crown Basin converging avalanche fronts

Seventh handcrafted course (7/F7), 17.85 m main descent with 39,836 solver particles including 15,808 movable grains (7,298 white / 7,298 blue / 1,212 higher-friction ochre grit). Both moving stocks converge into the same central corridor and independently reach runout. Direct finish t326 with 121 mixed moving-support ticks and 63 grit support ticks; separate lower shoulder launch selected with L while ready, 65 dry-movement ticks and 182 recovered-carrier ticks, finish t322. Feedback-disabled run t642 with zero carrier. Native Crown16/16, prior Rift17/17 and CPU21/21. No foreground human, solved board force or display FPS claim. Next Stage 5/6 author a distinct mountain mechanism with a consequential missed landing/recovery or dynamic support transition; move toward editable authored terrain/stock controls once varied course motifs are coherent.

### 01:57 checkpoint - Crown Stock Lab, interactive authored native reservoirs

Stage 5/6 first editable stock fixture rather than another duplicated course. Independently set finite west/east reservoir depths while Ready, including one-sided and empty dry controls. Canonical terrain, gate, seven courses and five rig profiles preserved. Max 21,888 native powder retained prior to drop; east-only 7,904 total powder (7,298 blue/606 ochre), downstream moving blue peak 5,507, moving powder peak 7,584; 193 actual native carrier contact ticks, peak carrier 2.477 m/s. Empty control zero powder/carrier/support. Native Stock19/19, canonical Crown16/16 and CPU21/21. Next extend editable authored geometry or genuinely different recovery mechanic; do not start procedural terrain before distinct crafted motifs and their native constraints are understood.

### 03:57 checkpoint - multi-element authored recovery

Crown Workshop now handles 17 fields, including two native terrain deformations and two pinned hazards, version 2 save with version 1 read compatibility. An actual reloaded edited lower-shoulder descent finishes t355 with 65 dry moving ticks, 170 recovered-carrier ticks, 6,982 moving grains and 7,296 finite stock conserved. Author18/18 plus three scoped regressions, 4/4 CTests. Next independently placed reservoirs/gates or multiple named launch points, no procedural terrain yet.

### 2027-01-01 03:57 checkpoint — Whiteout Grand, linked-sector mountain

Eighth native authored course, 25.25 m; 64,602 actual grains and 28,712 finite movable stock in upper white, middle blue and lower golden reservoirs. Two independent later gates open from measured preceding-material flow, not rider position; the matched no-drop control holds both. Real Flow Carve ride finished t420 with 287 surf ticks and moving support from all three stocks, peak 21,102 moving grains. Native 14/14 and CPU 74/74 (five new scene checks). GDI overview corrected for visible native grain dots at the larger scale. Original seven profiles/course-record identities remain unchanged; Grand is free ride. No foreground human, solved force/torque or full-FPS claim. Next meaningful Stage 5 dependency: alternative sustained or safe escape Grand line and actual aerial transfer/landing as useful, then higher-volume profiling rather than another record menu.
