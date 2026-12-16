## feat(physical sky): solar eclipses

### what

adds an optional "Solar Eclipses" setting to the physical sky feature (on by default).
when masser and/or secunda pass in front of the sun, the sun's light is multiplied by
`1 - covered area / area of the sun's disc`, using the same directions
(`SkySync::GetComputedDirection`) and angular radii (`sunDiskRad`, `masserDiskRad`,
`secundaDiskRad`) the feature already draws with, so what is dimmed matches what is on screen.

### why

the sun and moons are drawn by physical sky from its own directions and the light is overridden by it,
so mods that only touch the game's sun light (`Sun::light`) have no visible effect when physical sky is on.
there was no way for a moon to affect the sun's light at all.

### how

- `PhysicalSky::EclipseCover(...)`: circle-circle overlap area (exact), two moons combined as `1 - (1-a)(1-b)`.
- applied to `cbData.sunlightColor` right after the constant buffer is filled and before the
  directional light override reads it, so the sun disc, sky scattering and directional light all follow.
- new setting `eclipses` (json key), checkbox "Solar Eclipses" in the sun section.

### not in this pr

- an opaque moon-shaped silhouette over the sun disc (the sun dims as a whole for now).
- atmospheric glow on the moon limb.

### checklist

- [ ] builds on dev
- [ ] with physical sky + sky sync (southern path) a moon over the sun dims the scene, and it recovers when it leaves
- [ ] setting off = no change from current behaviour
- [ ] saved presets without the new key still load (default on)
