# Stage 6 — view-depth sorted particles (GLES 3.1)

Previously each alpha emitter was internally sorted, but its particles were
submitted as one item at the emitter's average depth. Particles from another
emitter or a glass pane could not be inserted between them. Additive and
multiplicative particles had separate later passes.

The GLES renderer now snapshots the visible world-space particles (the scene
API's scratch array does not survive the next emitter query). Every valid
particle is put in the existing back-to-front translucent brush queue at its
individual camera-space Z. Ordinary depth-tested alpha billboard sprites also
join this queue, including their existing Z bias. Stable sorting preserves
deterministic ties. Mixed additive/alpha/multiplicative effects respect that
order; a purely additive queue without competing alpha surfaces or sprites
avoids the sort.

The renderer continues to read the opaque depth buffer without writing
depth, preserves fog and blend states and coalesces consecutive compatible
material runs. It does not change sizes, emission rates, particle textures,
colour, alpha, lifetime, snow motion, or the simulation. Rotatable and
no-depth sprites, additive/multiplicative sprites, really-close/view-weapon
effects, sky, canvas/laser geometry and mirror overlays retain their passes.

Limits: centre-depth sorting is not exact order-independent transparency.
Intersecting/large transparent polygons and separately rendered translucent
models, polygrids and canvases may still overlap incorrectly. There is a
CPU cost from snapshots and a stable sort; actual Pi 5 frame time depends
on how many particles and alpha state transitions are visible. No extra
render target or per-pixel linked list is required.

Controls:
- LT_PARTICLE_SORT=0 restores the previous GLES system-centroid ordering.
- LT_PARTICLE_SORT_SPRITES=0 keeps the old sprite pass while sorting particles.
- LT_LEGACY_ALPHA_ORDER=1 retains the earlier separate alpha passes.
- LT_PARTTRACE=1 reports particles, emitters, sprites and brush polygons.

The asset-free world-rendering regression tests interleaved emitters using a
reused scratch buffer, a glass pane between particles, depth-tested and
NOZ sprites, and both fallback switches. Software and Metal retain their existing traversal.
