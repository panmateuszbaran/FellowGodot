# FellowEngine — milestone 257 report (the clouds)

Status: **FINAL** (2026-11-28). Branch `fellow/geometry`. Decision 0398.

The owner, after milestone 256: "the clouds look poor at our place". On the RTX at 1080p the square's clouds were
boxes and towers fluted by vertical streaks by day, dark grey smoke at night.

* **Domes** (`post/clouds/domes`, on with the realism). A cloud's top over a ground point had risen from 0.3 of the
  layer at its footprint's rim: every footprint stood up as a wall (0.66 km in the showcase's 2.2 km layer), flat on
  top. Now it rises from the rim as a dome's, the tallest where the weather field peaks, and the shape noise is
  thresholded by the profile times the coverage (Schneider's form): where a dome thins, only the noise's crests stay —
  bulges, cumulus with flat bases.
* **No streaks.** The weather field's two finer octaves (decision 0324) were the same at every height: on the walls,
  vertical stripes. They vary with height now.
* **Billows, not foam.** At 1080p the cauliflower and turbulence octaves covered the domes' thin surfaces in a white
  foam: lighter (0.35, 0.12), and the light march does not see the turbulence.
* **Moonlit at night.** The showcase dims its sky's sun to a tenth of the moon for the stars, and the clouds take their
  light from it: a fifth of the scene's moon, white — dark grey smoke over a navy sky. `post/clouds/light_color`
  multiplies the clouds' light (not the air's in front of them); the night sets it to a bluish moon five times as
  bright: moonlit clouds, silver towards the moon, the sky as it was.
* RTX: the clouds' pass 0.91 → 1.0-1.09 ms over the square; the frame within noise. The regression suite: 47 of 48
  exact, the sky scene blessed with the domes.

![The square's clouds before and after, by day and at night](showcase/clouds_m257.jpg)

Next: the cascades dropped where the virtual shadow map covers the view (decision 0396's open point), then hair.
