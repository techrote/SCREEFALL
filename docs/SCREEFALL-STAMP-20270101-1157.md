# Exact broad-view ellipse stamping (2027-01-01 11:57 wake)

Base: `29a04f378891e9c4ba0e485f58b8f4c9d3b195a1` (PR #1). Dense footprint suppression already removes identical overwritten footprints; GDI Ellipse invocation per surviving particle remains the dominant cost. This increment replaces those individual calls only on the broad cameras and only for an explicit top-down 32-bit BI_RGB DIB. It samples GDI itself at each encountered bounded radius with its null pen and solid white brush, extracting the exact nonzero pixel spans. Then the production loop fills the same clipped spans in the same stable depth order and color. The geometry is not approximated. GDI is flushed before direct pixel writes; overlays continue in GDI after the writes. Rider, legacy comparisons, missing DIB and unsupported radius/mask cases use original ellipses. The ordinary paint buffer and save path now expose their DIB pixels to this renderer; compatible bitmap fallback remains available. No simulation, stock, material, input, culling, depth ordering, scoring, or arbitrary particle budget change.

## CPU-only qualification
MSVC C++20, independent standalone clipping fixture with no CUDA or native solver link: 5,150/5,150. Checks every pixel and exterior canary for positions extending beyond all edges, extreme signed horizontal coordinates, and overwrite order. CMake registers the CPU fixture and focused native witness.

## Native exact comparison
DevRig GTX1650 SUPER CUDA SM75, MSVC 19.44. Fresh production core and viewer compiled; retained immutable solver archive SHA256 62FED8198269CC4BA1258B1D00452910334650942F4B38FDB5C137FB747DAB33, same as exact predecessor qualification. Core source Git blob b6f77f521da5c909ed15b7cb476331fcd24a2f84 matches the live base. No foreground interaction; shared GPU mutex acquired and released. Hidden `screefall-play --stamp-witness <isolated-dir>` uses ordinary View and actual native step path.

36/36 checks, 15 complete 1120x760 top-down DIB pairs byte-identical, alternating old/new render order with GdiFlush included, same stock, coverage and draw counts. Witness explicitly verifies production stamp on Overview/Plan, original GDI fallback on Rider, and original GDI reference for all. Actual Grand 64,602 finite particles, 28,712 real powder grains, peak 21,102 moving after 180 actual advancing ticks; riding state preserved.

| State | Camera | Covered | Original GDI ms | Stamp ms |
|---|---|---:|---:|---:|
| Ready | Overview | 24,257 | 101.426 | 28.541 |
| Ready | Plan | 37,954 | 70.804 | 26.859 |
| Tick 180 | Overview | 20,224 | 109.737 | 29.583 |
| Tick 180 | Plan | 22,898 | 98.885 | 28.168 |
| Tick 180 | Rider (fallback) | 0 | 63.579 | 63.592 |

Three-pair mean local offscreen observations, not complete FPS, general hardware guarantee, foreground play, Vulkan or AMD qualification. Native executable SHA256 22C4CED8C18A96F491D5E5C3B6A37F0C296E203E9B3D99EA8812BF11115BD804. Native receipt SHA256 1E3326AE30E935DFA0B30069F9548C3A8D42AF4203D194D67A485351C3B6658B, exit 0, empty stderr.

No old route matrix replay or remote write.
