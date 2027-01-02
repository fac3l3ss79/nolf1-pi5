# Linux room haze calibration (default)

The Monte Carlo cutscene in `Worlds\t05s01` now automatically uses the
S3/S4/S4b room haze corrections, with the final contrast of 1.80.
No launcher variables or modifications to the original game data are required.

```bash
./run-rpi5.sh "$HOME/Jogos/No One Lives Forever"
```

This correction is scoped to the normal alpha-blended indoor smoke
PolyGrid using `Spr\Spr0033.spr` in that exact world. It uses periodic
filtering and a geometry-local 18% perimeter fade (S3), restored moving
density variation (S4), reversed UV drift (S4b), and the final contrast.
The blue 9x9 training-pool grid is permanently excluded from the haze
selection and receives the separately validated water correction described
in README-rpi5-water-surface.md.
The original frame, mesh, alpha, colour, blend operation, authored UV
scale animation and depth testing remain in use. Filtered texture variants
are cached privately, including their mipmaps. No other world, ordinary
water, particles, additive flares, steam, lighting or collision is changed
by these defaults.

## Default settings and optional overrides

| Environment variable | Default | Purpose |
| --- | --- | --- |
| LT_HAZE_ROOM | 1 | Set 0 to disable the room-specific correction |
| LT_HAZE_ROOM_DYNAMIC | 1 | Set 0 to compare with the softer S3 path |
| LT_HAZE_ROOM_CONTRAST | 1.80 | Indoor density contrast around mean alpha (0..3) |
| LT_HAZE_ROOM_DIRECTION | -1 | Corrected drift; use 1 for the original S4 drift |
| LT_HAZE_ROOM_MOTION | 1.00 | Added UV motion and warp rate (0..3) |
| LT_HAZE_ROOM_DETAIL | 0.65 | Indoor detail mix (0..1) |
| LT_HAZE_ROOM_SOFTEN | 5 | Broad filter level (0..6, limited by texture size) |
| LT_HAZE_ROOM_ALPHA | 0.65 | Texture opacity multiplier (0..1) |

Higher contrast increases the difference between denser and thinner
patches instead of increasing the whole room's opacity. The UV pan
interprets the constant authored pan values as texels/second and adds a
small deforming offset. This is a calibrated rendering approximation,
not a verified original LithTech rate convention. Motion respects
LT_NOSPRANIM.

The room correction is enabled by default; restart after changing any optional tuning setting.

## Training pool

The water grid no longer participates in room-haze comparisons. The
validated water correction is permanent and independent of smoke settings.

## Asset-free regression checks

```bash
c++ -std=c++17 -O2 engine/linux/test-haze-calibration.cpp engine/render/lt3d.cpp -o /tmp/nolf-haze-test
/tmp/nolf-haze-test
python3 engine/linux/test-haze-room-gles.py
```

The second test requires Mesa EGL/GLES on the test host. The helper tests
cover default and override settings, scope, periodic filtering, density,
UV motion, and the CPU/GLES edge feather. Visual calibration on a Pi
still requires the installed game data.
