# SCREEFALL design and initial prototype roadmap

> **Current direction (30 December 2026):** See [LIVE AVALANCHE SURFING EPIC 002](SCREEFALL-EPIC-002.md) and [Issue #2](https://github.com/techrote/SCREEFALL/issues/2) for active multistage implementation. This initial plan is retained for reference and baseline evidence.

## What makes it a game

The mountain is a moving surf break. The rider navigates a slope by reading the front, choosing a sidehill line, then managing edge bite and board pitch. Powder can carry a clean traverse or swallow a stalled board. Loose scree makes for fast, skittery maneuvers. Fixed icy rock offers a shortcut with weak edge grip and a hard landing. The fun is trading altitude, speed and control, not pointing downhill until an arbitrary timer expires.

### Start, ride, return

- Start on a ready shelf with the downhill line visible. Begin a ride with a deliberate drop-in. A physically supported snow mass sloughs when the course gate or rider disturbs it. Give a useful visible cue before the slide front arrives.
- Use lateral steer/lean, edge/brake, and a small deliberate hop. Make neutral stance legible; distinguish carving from sliding, airborne pitch, a recoverable wobble, and a committed wipeout. Keep only controls that make the first slope more fun. Put camera controls on independent inputs.
- Score finishing intact first. Optional later challenges can reward a sustained carve, a landed ridge transfer, flow, or time. Derive rewards from the actual run state and surface events, not from avalanche playback or pre-scripted success triggers.
- Recover to a checkpoint if trapped, or restart rapidly from a repeatable initial scene. Reset must reproduce grains, collider poses, rider state, camera and score; old impulse/events must not leak. A checkpoint is a new named setup until full simulation snapshots for continuing are proven.

## Engine ground truth

Granularity provides CUDA/HIP particles, Vulkan presentation, Standard/Snow/Mud models, scene colliders/SDF, controllable collision poses, and stock viewer/editor. There is no ready snowboard solver. Existing collider movement displaces particles; `Sim::readColliderImpulses()` reports accumulated linear reaction impulses per collider, not torque, stance or a solved rigid body. Audit stepping, units and host/GPU synchronization before using it. Measure actual slide travel, local sampled support and board displacement instead of inferring gameplay from a pretty particle surface. Visual up-res is not collision geometry.

## Implementation ladder

1. **Native avalanche witness.** Add an opt-in ride entry without replacing the original editor. Author a compact powder bowl with a stable outboard ridge, fallback ledge and boulder pinch. Let Snow/Standard grains build a real moving front against fixed terrain. Use a repeatable fixture, not a timeline clip. Compare sealed vs released snow; show board intersection actually displaces the slide. Save an exact visual and timing receipt.
2. **First complete playable descent.** Drive a modest board collider using rider steering, lean/brake, gravity projected on the terrain and honest static terrain support. Expose visibly different clean traverse, powder stall, and wipeout/retry behavior. For any motion not yet solved by granular feedback, say so; don't claim two-way simulation. A short route with purpose, satisfying camera and reset earns the first portable evaluator.
3. **Make the snow push back.** Try limited impulse-based feedback with an explicit step boundary, filtering, capped response, baseline with feedback disabled, and nonblocking/cadenced sampling where justified. Distinguish forward drag, one-edge burial, crest release and landing from contact noise. If force readback is too costly, use bounded spatial support approximations tied to the actual simulated state and disclose the tradeoff. Steer locally; no engine-wide rewrite.
4. **Three distinct descent problems.** Add a ridgeline transfer, confined boulder chute and long mixed-material basin after the first line is readable and fun. Hand-author aggressively different slope shapes and interruption points. Offer multiple natural lines without prescribing a route. Introduce visible ice/rock/dense powder distinctions, strong mountain lighting, granular dust and readable silhouettes; never use FX to mask collision mismatch.
5. **Polish and deliver.** Tune recovery and camera in spray, scale low-memory settings on the GTX 1650 Super, confirm two distinct approaches from a clean reset, and package a reproducible Windows evaluation build. Consider longer courses, procedural remixing and tricks only after the complete loop works.

## Verification

Native report per milestone: exact commit, build target, GPU, actual versus render-only particle counts, sampled frame and solver times, visible success and failure, limitations, and next meaningful milestone. Start around 30k–60k simulation particles as an experiment, not a budget guarantee. Review the representative changed behavior on the normal entry point, not a repetitive path matrix. Keep Play and editor normal paths distinct; no fake green reports from compile-only or graphics-only proof.

## Authoring direction
Before any procedural remix, expand the bounded Crown Course Workshop into a multi-element native authored course editor, including local terrain deformation, independently positioned/contained reservoirs, multiple physical gates and starting points, route hazards and validation. Save/reopen must reproduce native collision/geometry and stock identities. Qualification should exercise actual distinct risk/recovery situations on a changed authored map, not only stock permutations. Keep canonical courses and rigs independently selectable.
