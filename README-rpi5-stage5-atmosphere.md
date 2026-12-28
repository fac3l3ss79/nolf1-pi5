# Stage 5 — authored atmospheric fog and moving cloud shadows (GLES 3.1)

Uses the game's existing WorldProperties and global panning API rather than
inventing sky artwork, a day/night cycle or global colour grading.

- WorldProperties' VFog settings reach the existing GLES world/skin shader.
  Integrates a clamped, linear density profile between the eye and the
  fragment; density declines between the authored heights. Combines with
  distance fog, respecting FogEnable, FLAG_FOGDISABLE and blend-specific fog
  colours. No height fog on sky objects, view weapons or already-rendered
  mirror samples. The precise legacy vertical-fog equation is not established;
  this is a bounded approximation (VFogMax treated as a 0..255 opacity cap).
- Implements GLOBALPAN_SKYSHADOW's SetGlobalPanTexture (loads the actual
  requested texture from the mounted game data), and SetGlobalPanInfo.
  Authored X/Z speeds now both work (the game had read X for both).
  The shader scrolls and tiles the requested mask in world X/Z coordinates.
  Offsets are interpreted as texels, scale as world units/texel; original
  renderer's exact mapping/strength is not verified.
- Only a level requesting PanSky with a valid texture can display this effect.
  CloudMapLight is respected. The exact v62 receiver surface flag is not
  verified; the main static BSP's non-fullbright, nontransparent, upward or
  vertical polygons are tested once using an upward collision ray from their
  centroid. Only those with no roof hit receive shadows. The derived mask
  is cached, including across reflection passes. This conservative heuristic
  can miss walls/terrain or misclassify large polygons and collision-only
  roofs; moving models, characters and transparent surfaces are not receivers.
- Cloud masks modulate baked lighting only. Lamps, flashlight, existing
  lightmap animations, sky, mirrors and global scene light scale are not
  replaced. Reflection passes evaluate the same atmosphere from their own
  camera and do not fog or darken the sampled reflected image twice.

Controls:
- LT_VERTICALFOG=0 disables new vertical fog (linear fog remains).
- LT_CLOUDSHADOWS=0 disables the cloud effect and receiver calculation.
- LT_CLOUDSHADOWS=1 overrides CloudMapLight, but still requires PanSky and
  an actual texture, valid collision data and exposed world receivers.
- LT_CLOUD_STRENGTH=0.35 (default, bounded 0..1).
- LT_ATMOSTRACE=1 logs map activation, height fog and scrolling offsets.

Synthetic GLES tests cover height-dependent fog, fog-disabled surfaces,
moving cloud mask, non-receivers and reset between passes/frames. Validate
against your own installed levels. No game assets included or modified.
