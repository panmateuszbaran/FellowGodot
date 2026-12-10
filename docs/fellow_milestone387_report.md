# FellowEngine — milestone 387 report (the kit's weather and fire as play)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0544 (tools). The cloud container; no GPU.

## What

The prototyping kit gives FellowEngine's weather and fire one line each, but none of its examples used them. An agent
starting a game had nothing to copy for weather that changes in play, or for a fire the player lights. The new
example, `tools/fellow_agent/proto_beacons/` (148 lines), is "Beacons":
* five stone cairns with wood on them stand on the hilltops of a dusk landscape of grass that parts round the player;
* walking to one and pressing F lights it (`P.fire()`);
* a drizzle builds into a storm over two and a half minutes: the rain, the wet ground and the wind rise with it, and
  lightning comes at the end;
* all five lit wins; the storm breaking first loses.

On Compatibility, which neither simulates nor draws the gas, a lit beacon showed nothing. `P.fire()` now puts a glow
and a light where the flames would be there.

## Checks

| renderer | play steps (title, F from afar and beside, the storm, all lit, restart, lost) |
|---|---|
| Forward+ | pass (83 s on lavapipe) |
| Mobile | pass, the flames drawn |
| Compatibility | pass, a glow and a light on the lit beacon |
| headless | pass (the selftest) |

The selftest passes, 67 of 67, with two new checks for the example.

## Next

* Volumetric fog on Mobile: the largest gap left in milestone 383's survey (the kit's night preset uses it).
* Dithered hand-overs on Mobile and Compatibility.
