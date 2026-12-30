# SCREEFALL development journal

## Engine seed

- Donor: Granularity-Hyper `cbdf62260417525539e553c23d2a40378c68aca9` (Granularity 0.3.5 history). Preserved engine, original artist/build documentation, Blender integration, examples, notices and submodule pointers.
- Design decision: downhill avalanche surfing, not avalanche salvage. First proof is a real released moving snow front and visible interaction with a controlled board.
- Source evidence: `src/sim.h` defines Snow, Standard and Mud models and exposes per-collider accumulated reaction impulses; `src/colliders.cuh` accumulates linear impulse. An impulse measurement is not a board solver. The first prototype should document which motions are rider-driven and what feedback actually comes from the grains.
- Qualification: documentation and source import only. No compilation, GPU build, gameplay or timing claim for the seed.
- Next: build the stock donor on the isolated target machine, then implement and witness the first real avalanche slope and board interaction.

Append exact head, touched paths, baseline and result, pass/fail limitations, lesson and next concrete task for each productive milestone. Record failed approaches if they change the next decision. Do not repeat a prior proof unless a change invalidates it.

## Slate Bowl — first native ride checkpoint

- Native core: authored banked terrain of fixed particles, lower slate outcrop, 2,544 Standard powder grains, a retracting held-grain gate, a 45-grain board attached to a controlled grip. No prerecorded particles or avalanche trajectory. Uses the donor CUDA solver, stable identity snapshots, gravity, and collisions.
- Controls: deliberate Space drop, left/right steering with damped lateral velocity, Down brake, reset. Local sampled powder attenuates downhill acceleration. Reaching the downhill finish sets success; edge crossing or fast outcrop collision sets wipeout. Score integrates actual board displacement with steering bonus. This is a restrained kinematic ride approximation, not a solved snowboard rigid body, Snow constitutive model, airborne pitch, contact torque, or GPU-to-board impulse feedback.
- DevRig GTX 1650 SUPER (4 GiB), MSVC 19.44, CUDA 12.8.93, SM75, Ninja Release: both standalone game and witness compiled. An initial test exposed excessive drag and a lateral restoring force that kept rider from completing the course. We moderated drag and removed artificial lateral centering; binary steering now works.
- Matched 180 ticks: closed gate 0/2544 powder grains passed the gate, mean downhill drift 0.039 m; open with braked board 426/2544 crossed, drift 0.280 m; open with no board 453/2544 crossed, drift 0.316 m. Matching the same 2544 permanent powder IDs at this tick gives mean position difference 0.26526 m with the board present versus absent: the actual particles respond to the board geometry, not a visual wake effect.
- Keyboard-equivalent lean (-1 for 23 ticks then neutral) finished at tick 258, x=3.180 m, z=0.381 m, speed 2.165 m/s, score 5.153, actual downhill mean powder travel 0.717 m, 736 crossed. Braking kept x=-1.950 at tick 180 while the avalanche continued. Holding right caused wipeout at tick 39, z=1.191 m. Reset restored x=-1.950, z=0.790, score/ticks/powder travel zero and original powder count. The native witness returned exit 0.
- Qualification limits: no foreground/UI interaction or screenshot was performed in this scheduled run, no Vulkan SDK on target, full upstream editor/AMD not compiled. GDI window is built but playability and appearance need hands-on confirmation. Next: evaluate visual/readability and control feel, then consider Snow model, terrain refinement, more sustained powder surfing and actual impulse-informed or sampled support feedback, with controls.
