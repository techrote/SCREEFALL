# SCREEFALL development journal

## Engine seed

- Donor: Granularity-Hyper `cbdf62260417525539e553c23d2a40378c68aca9` (Granularity 0.3.5 history). Preserved engine, original artist/build documentation, Blender integration, examples, notices and submodule pointers.
- Design decision: downhill avalanche surfing, not avalanche salvage. First proof is a real released moving snow front and visible interaction with a controlled board.
- Source evidence: `src/sim.h` defines Snow, Standard and Mud models and exposes per-collider accumulated reaction impulses; `src/colliders.cuh` accumulates linear impulse. An impulse measurement is not a board solver. The first prototype should document which motions are rider-driven and what feedback actually comes from the grains.
- Qualification: documentation and source import only. No compilation, GPU build, gameplay or timing claim for the seed.
- Next: build the stock donor on the isolated target machine, then implement and witness the first real avalanche slope and board interaction.

Append exact head, touched paths, baseline and result, pass/fail limitations, lesson and next concrete task for each productive milestone. Record failed approaches if they change the next decision. Do not repeat a prior proof unless a change invalidates it.
