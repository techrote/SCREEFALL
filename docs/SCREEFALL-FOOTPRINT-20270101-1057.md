# Dense exact footprint marking, Grand broad camera (2027-01-01 10:57 wake)

Exact base `0790f2280406cc2b81ed53c39acc41acfd77616d` (PR #1). The prior visible-subsequence sort and exact opaque ellipse duplicate suppression are retained. One common radius covers every authored native grain in these broad views. Instead of allocating a separate hashed node for each visible integer footprint, the new production path uses one bit per integer center in the actual bounded extent; this represents exactly the same center/radius keys. A fixed 8,388,608-bit ceiling limits the dense allocation to 1 MiB; mixed radii or excessive extents fall back to the original exact hash. Negative coordinates and extreme signed bounds are handled without signed overflow. No depth sorting, material, camera, simulation, stock, input or scoring change. Rider remains untouched. The hash arm is accessible via the hidden comparison witness only, not normal controls.

## Host-only qualification

CloudPC GNU C++20 -O3 standalone actual authored scene-builder fixture, not CUDA or GDI: 35/35 checks. Exact retained indices and count match the old hash for negative/equal/duplicate footprints, differing radii, empty input, wide extent and INT32 extremes. Grand actual 64,602 authored grains projected using the native broad-camera constants (1120x760), stable depth order. Suppression-only 25 repeats per arm, order ABBA, copies outside timing.

| Camera | Inputs | Covered | Prior hash mean ms, two arms | Dense mean ms, two arms |
|---|---:|---:|---:|---:|
| Overview | 64,602 | 24,257 | 8.849 / 4.035 | 0.402 / 0.498 |
| Plan | 64,602 | 37,954 | 8.613 / 6.510 | 0.741 / 0.947 |

These are isolated selection costs under CloudPC load, not a full rendered frame or live GPU test.

## Actual native changed-path receipt

DevRig GTX1650 SUPER CUDA SM75, MSVC19.44; freshly compiled exact production core and updated viewer linked against retained immutable solver archive SHA256 62FED8198269CC4BA1258B1D00452910334650942F4B38FDB5C137FB747DAB33. Core and dependency source raw Git blobs verified against exact base, including sim.cu/h, scene.cpp, fatal.cpp/h, screefall_course.h and screefall_motion.h. Same archive as previously qualified predecessor. GPU lease acquired and released, no foreground window.

Hidden `screefall-play --footprint-witness <isolated-dir>` uses the ordinary View input and step path. At Ready and after 180 actual advancing native ticks, compare three paired full 1120x760 GDI DIB frames per broad camera, against the exact predecessor hash suppression after otherwise identical current cull/sort. Alternating render order, GdiFlush included. **25/25 checks passed**, 12 full DIB pairs byte-identical, all draw and coverage counts identical, 64,602 finite actual particles / 28,712 real powder grains retained, peak 21,102 moving. Exit 0, empty stderr.

| Camera and state | Covered | Previous hash full render mean ms | Dense full render mean ms |
|---|---:|---:|---:|
| Overview, tick 0 | 24,257 | 116.700 | 102.373 |
| Plan, tick 0 | 37,954 | 77.504 | 73.350 |
| Overview, tick 180 | 20,224 | 115.008 | 111.120 |
| Plan, tick 180 | 22,898 | 111.004 | 101.840 |

These three-pair mean values are local offscreen observations only, not full FPS, a general rate guarantee, foreground play, Vulkan, or AMD qualification. GDI drawing still dominates the application cost. The new CPU and native witnesses are registered in CMake; compiled and directly executed as focused targets, no full historic route/sample matrix.

Native executable SHA256: 59A272D62C958C5EF1AFFFCD8C2C8C6949861985E4627A56D638A79AA843E204
Native log SHA256: 5DF97FB20D1840755E6D70FDA90789702F1D09B25805D1C28C7D8376FDFBC4F1
