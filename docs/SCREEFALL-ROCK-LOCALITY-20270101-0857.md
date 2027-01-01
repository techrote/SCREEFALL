# SCREEFALL — Locality-first rock impact (2027-01-01 08:57 UTC)

Exact base `b81da53268a78fca76c01854a7c5e67730649fc1`, no changed course geometry, stock, physics thresholds or input. Existing ride update scans all rock particles and evaluates analytic/draft terrain before excluding distant particles. The same strict board-local box now excludes distant grains first; only candidate grains evaluate terrain. The speed guard, material identity, strict axis bounds (.20/.14/.10 m), strict raised-ground test (+.05 m), first-hit short circuit and pre-existing wipeout precedence are unchanged. Ground is pure and the native particles remain authoritative; no cached stale terrain or changed solver/readback cadence.

## Native CPU test

`rock-impact-locality-cpu` uses the actual production helper and an independent exact predecessor predicate. It constructs actual native authored Scene geometry for every canonical course and an edited Crown (two hazards, two hill offsets, .30 m runnel), converts its stored positions/materials to ParticleSamples, then samples 160 board poses across the mountain with two heights and four lateral offsets (162 edited Crown including explicit hazards). It also tests strict equality boundaries, wrong material, NaN and raised-ground controls. Matched all 1,513 checks, exit 0. Old/new paths agreed at every sample, including real authored hazards. Native source was built with pinned MSVC 19.44 / CUDA 12.8 static dependency archive; exact raw Git identities independently checked for changed predecessor files, sim.h, sim.cu, scene.cpp, fatal.cpp/.h, course/motion headers. The prebuilt archive SHA-256 is 62fed8198269cc4ba1258b1d00452910334650942f4b38fdb5c137fb747dab33. Fresh core and test object were compiled and linked before the archive. No Sim instance or GPU work, no foreground, no driver changes.

| scene | total authored grains | sampled poses | hits (both) | terrain calls old -> new | measured old ms/query (AB/BA) | new ms/query (AB/BA) |
|---|---:|---:|---:|---:|---:|---:|
| Slate | 7,777 | 160 | 6 | 796,288 -> 902 | .098/.101 | .00553/.00554 |
| Ridge | 12,186 | 160 | 3 | 996,205 -> 623 | .396/.404 | .01515/.01455 |
| Whiteout | 22,911 | 160 | 6 | 1,205,852 -> 608 | .670/.543 | .03156/.02847 |
| Whiteout XL | 32,649 | 160 | 10 | 1,330,811 -> 612 | .489/.580 | .02418/.02402 |
| Black Needle | 41,254 | 160 | 4 | 2,378,870 -> 506 | .876/1.256 | .03164/.03152 |
| Rift | 36,937 | 160 | 6 | 2,584,600 -> 819 | 1.141/1.152 | .03915/.03098 |
| Crown | 39,836 | 160 | 0 | 2,378,080 -> 760 | 1.121/1.147 | .03115/.05198 |
| Grand | 64,602 | 160 | 8 | 4,346,444 -> 790 | 2.307/1.800 | .08506/.08678 |
| edited Crown | 40,081 | 162 | 2 | 2,447,156 -> 759 | 1.380/1.793 | .04817/.04792 |

Grand's mean timed predicate improved ~23.9x, about 1.97 ms saved per tested query; ~5,502x fewer terrain evaluations. These are wall-clock CPU predicate timings on DevRig in one AB/BA session with other work active; not a full frame, not a native active avalanche run, and not a GPU or overall FPS claim. Initial authored sample order differs from live snapshot sorting; first-hit results are order independent, timings may vary. Benchmark uses real existing scene builder with no synthetic particle inflation; no stock or output state altered. CTest registration added, focused executable was compiled and run directly (full CMake configure/CTest not repeated). Executable SHA256 ea22216cdb745179838ea33445dadb9122017aa3f32eddd093979a9e4eec43e6, receipt SHA256 1882507b5696cf9332a343f42eb701e68b76c32d0d75f24dee6c1fd4ff4c2b60. Next measured full live native predicate/frame trace if the changed behavior warrants it, or another distinct moving-powder handling increment; no repeated course marathons.
