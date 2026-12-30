# SCREEFALL

**Surf the avalanche.** A downhill board game set on a mountain that breaks loose under you. Cut across a moving powder face, bank through a rock chute, hop a ridgeline, then land on snow that may no longer be where you left it. Alternate between riding with the slide and escaping onto firmer ground.

**Status:** First standalone native ride prototype (Slate Bowl); CUDA headless behavior qualified, Windows GDI game compiled but awaiting hands-on review. This repo preserves the Granularity-Hyper source history at `cbdf62260417525539e553c23d2a40378c68aca9`. The original Granularity simulation editor remains available separately. See the build guide for the new native ride target.

- [Game design and milestones](docs/SCREEFALL-ROADMAP.md)
- [Build and development guide](docs/SCREEFALL-BUILD.md)
- [Development journal](docs/SCREEFALL-JOURNAL.md)
- [Original Granularity README](docs/GRANULARITY-README.md) and [artist guide](docs/START.md)

## The first ride

A single short bowl: launch on a fixed rock shelf and carve into a sheet of real simulated snow. Hold an edge to cross the fall line, release it to pick up speed, brake before a boulder pinch or take the ridge for a jump. Catch a clear landing or wipe out and retry quickly. The snow must do something to the ride, and the ride must leave a visible wake. No salvage objective or prerecorded avalanche.

Built on [Granularity by msa206](https://github.com/msa206/Granularity) via [Granularity-Hyper](https://github.com/techrote/Granularity-Hyper). See [GPL-3.0-only](LICENSE), [limited linking permission](LICENSING.md), [third-party notices](THIRD_PARTY.txt), and [CC0 examples](examples/CC0-1.0.txt).
