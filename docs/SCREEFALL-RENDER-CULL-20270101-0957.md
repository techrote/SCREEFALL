# Grand avalanche GDI locality and exact overdraw (2027-01-01 09:57 UTC)

Base #1 8ef3fd3cdbd20a8b9f0cbaa9fbcf189c4dd1af31. The actual GPU particle stock remains intact; this changes only GDI presentation of native snapshots. The old renderer sorted every grain before testing projected client bounds and drew all intersecting opaque ellipses, including identical footprints later completely overwritten. Candidate projects once, collects the same visible subsequence, caches its exact original depth expression, stable-sorts it and draws in the same order. The global 95th-percentile powder frontier still scans all grains. Overview and Plan additionally remove only an earlier ellipse when a later solid null-pen ellipse has exactly the same integer center and radius. No approximate coverage, blend, physical culling or particle cap. Rider skips deduplication; its small overlap did not warrant a hash pass. Old full-sort path retained only for the opt-in witness. Default paint and BMP capture use the candidate.

## Actual native proof

DevRig GTX 1650 SUPER SM75, MSVC 19.44 and retained CUDA12.8 native solver archive SHA256 62fed8198269cc4ba1258b1d00452910334650942f4b38fdb5c137fb747dab33. Recompiled exact production screefall.cpp (base blob b6f77f52) and changed viewer against the retained library. Twenty-two dependency source/header blobs matched remote base byte-for-byte, including sim.cu/h, scene.cpp/h, screefall_course.h, screefall_motion.h, fatal, GPU, grids, colliders, constitutive, solids, tasks, work, past and particle sources. No dependency installation, solver edit or public binary.

Run screefall-play --render-cull-witness <isolated-dir>. It compares complete native 1120x760 32-bit DIB pixel bytes against the retained old-sort/draw path on the same actual GPU snapshots. Each comparison includes full native frame/HUD, original intersecting ellipse count and exact accounting for removed draw calls. Uses ordinary View input/steps, without desktop focus or teleportation. Three cameras at ready and tick 180, plus 24 consecutive paired Rider frames at ticks 101–124; timed order alternates, GdiFlush included. Final actual **65/65 checks passed, 30 full DIB pairs byte-identical, no stderr**, all 64,602 particles retained and exact unchanged powder stock, zero nonfinite positions, 21,102 peak moving powder, 180 actual riding ticks, reset exact. Stable equal-depth tie order by construction, tested observed frames, not every possible scene or human play. CTest registered but not run via CMake; hidden native witness directly executed.

| Camera / native state | Previously sorted → candidate | Old draws → new draws | Old → new full render ms |
|---|---:|---:|---:|
| Grand overview, tick 0 | 64,602 → 64,602 | 64,602 → 40,345 | 146.858 → 112.305 |
| Grand plan, tick 0 | 64,602 → 64,602 | 64,602 → 26,648 | 144.537 → 76.574 |
| Grand overview, tick 180 | 64,602 → 64,602 | 64,602 → 44,378 | 159.403 → 114.186 |
| Grand plan, tick 180 | 64,602 → 64,602 | 64,602 → 41,704 | 143.982 → 128.251 |
| Paired Rider 24-tick mean | all → visible only | same visible | 65.014 → 60.887 |

Rider total sorted inputs across all 26 compared Rider frames: 1,679,652 → 388,181 (76.9% fewer). All 30 matched frames combined 646,589 → 541,256 actual ellipse calls. Preliminary cull-only run 64/64 (68.844→62.941ms Rider mean); a full-camera dedup trial also passed 65/65 but removed only ~1.5% Rider draws so final dedup is broad-view only.

Actual step-call / synchronous snapshot / CPU sample averages over the same 24 consecutive moving ticks: 2.879 / 2.742 / 0.339 ms. Step call and snapshot synchronization are not separate hardware kernel timings. These are measured offscreen DIB render costs, single-state wide-camera samples and continuous live-snapshot Rider mean, **not** a frame-rate or graphical human-play claim. Wide-view GDI still dominates at high stock; a separately qualified raster path may help, but don't sacrifice physical stock or claim a rate until actual ordinary UI measurements. No controls, scoring, dynamic stock or course changed.

