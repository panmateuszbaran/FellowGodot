# FellowEngine — milestone 271 report (the night's leak at exit; the brazier tried)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0413 (REJECT).

* **The leak at exit after a night** ("Pages in use exist at exit in PagedAllocator: VariantPools::BucketMedium", in
  the night's long-play check and in runs since milestone 242): on the RTX, two-second runs of the showcase — the day,
  the hay cart, the climb, the osteria clean; the night leaking with or without the virtual shadow map, the clouds,
  FellowEngine's lights, the moon or the people's meshes. With `--verbose` the StringNames still referenced at exit gained
  `path`, `exit` and `shelter` at night: the crowd's people leaving and sheltering. A group's members name each other (`mates`, milestone 240's glances:
  `glance_at`), so their dictionaries form cycles and outlive the scene; after a night (or rain) some hold an osteria
  shelter place, whose `spot` is a Transform3D — left in Godot's variant pools. The crowd now breaks those cycles when
  it is deleted (`rooftops_crowd.gd`, `NOTIFICATION_PREDELETE`): the night, the rain and the day clean, no script
  errors (`shelter` and `fire` no longer among the StringNames left at exit).
* **The brazier's fuel and soot** (decision 0413, rejected): less soot, a thinner or shorter-lived smoke, less fuel —
  lower flames, but a cooler plume lingering as a wider grey cloud; none clearly better than the brazier as it is.
* Decision 0412 (milestone 270), checked further on lavapipe: with every caster new (dynamic, a level's first second)
  the first frame back 105 737 → 36 009 pixels differing from the pages kept whole (sharp; 121 casters predicted).
