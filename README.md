# SCREEFALL

**Surf the avalanche.** A downhill board game set on a mountain that breaks loose under you. Cut across a moving powder face, bank through a rock chute, hop a ridgeline, then land on snow that may no longer be where you left it. Alternate between riding with the slide and escaping onto firmer ground.

**Status:** Three selectable native surf courses: Slate Bowl, Ridge Chute and Whiteout Cascade; supported hop/landing, live sampled powder feedback, three camera views, actual moving-powder surf/contact clocks and actual offscreen action-handler/renderer verification. Manual foreground play and Vulkan qualification remain outstanding. This repo preserves the Granularity-Hyper source history at `cbdf62260417525539e553c23d2a40378c68aca9`. The original Granularity simulation editor remains available separately. See the build guide for the new native ride target.

- **[Active epic: live avalanche surfing, rider roster and monumental descents](docs/SCREEFALL-EPIC-002.md)** · [tracking issue #2](https://github.com/techrote/SCREEFALL/issues/2)
- [Original game design and milestones](docs/SCREEFALL-ROADMAP.md)
- [Build and development guide](docs/SCREEFALL-BUILD.md)
- [Development journal](docs/SCREEFALL-JOURNAL.md)
- [Original Granularity README](docs/GRANULARITY-README.md) and [artist guide](docs/START.md)

## Three native descents

Select 1 for Slate Bowl, 2 for Ridge Chute, or 3 for Whiteout Cascade. Slate: launch on a fixed rock shelf and carve into a sheet of real simulated snow. Hold A/D or the arrows to cross the fall line, brake with S/Down, Space to hop, C for overview/rider/plan views, P to pause, R to retry. Actual moving powder changes footing, drag and edge response; the board is still kinematic, not a solved snowboard rigid body. Catch a clear landing or wipe out and retry quickly. The snow must do something to the ride, and the ride must leave a visible wake. Whiteout adds a 13.15 m descent with two actual snow charges, a lower cornice released by the rider crossing the upper lip, ice and scree banks, and the choice of a quick hop-and-recover line or braking into the moving powder. The amber cornice trigger and teal outlet marks distinguish the intercept from a fast descent; the surf clock rewards actual nearby flowing grains only while the board is grounded and moving. Moving-contact time also counts a stationary board. No salvage objective or prerecorded avalanche.

Built on [Granularity by msa206](https://github.com/msa206/Granularity) via [Granularity-Hyper](https://github.com/techrote/Granularity-Hyper). See [GPL-3.0-only](LICENSE), [limited linking permission](LICENSING.md), [third-party notices](THIRD_PARTY.txt), and [CC0 examples](examples/CC0-1.0.txt).
