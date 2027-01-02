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
| LT_HAZE_ROOM_TRACE | off | Set 1 for room calibration, grid and motion diagnostics |

Higher contrast increases the difference between denser and thinner
patches instead of increasing the whole room's opacity. The UV pan
interprets the constant authored pan values as texels/second and adds a
small deforming offset. This is a calibrated rendering approximation,
not a verified original LithTech rate convention. Motion respects
LT_NOSPRANIM.

To compare with the pre-calibration renderer (with no generic selectors):

```bash
env -u LT_HAZE_TEXTURES LT_HAZE_ROOM=0 \
  ./run-rpi5.sh "$HOME/Jogos/No One Lives Forever"
```

To inspect the final defaults, with any earlier trial overrides removed:

```bash
env -u LT_HAZE_TEXTURES -u LT_HAZE_ROOM -u LT_HAZE_ROOM_DYNAMIC \
  -u LT_HAZE_ROOM_CONTRAST -u LT_HAZE_ROOM_DIRECTION -u LT_HAZE_ROOM_MOTION \
  -u LT_HAZE_ROOM_DETAIL -u LT_HAZE_ROOM_SOFTEN -u LT_HAZE_ROOM_ALPHA \
  LT_HAZE_ROOM_TRACE=1 \
  ./run-rpi5.sh "$HOME/Jogos/No One Lives Forever" 2>&1 | tee "$HOME/nolf-haze-defaults.log"
grep -E 'client entering|\[HAZE-ROOM\]|\[HAZE-DETAIL\]|\[HAZE-MOTION\]' "$HOME/nolf-haze-defaults.log"
```

The room detail trace should show contrast=1.80 and the motion trace
direction=-1. Neither diagnostic is printed in normal play.
LT_HAZE_ROOM_DYNAMIC=0 reproduces S3 for the smoke grid; LT_HAZE_ROOM_DIRECTION=1 and
LT_HAZE_ROOM_CONTRAST=1.35 reproduce S4 with the dynamic path active.

## Training pool

The water grid no longer participates in room-haze comparisons. The
validated water correction is permanent and independent of smoke settings.

## Optional generic haze diagnostics (S1/S2)

The generic texture selector remains opt-in: unset LT_HAZE_TEXTURES for
normal play. It matches case-insensitive partial source/frame paths, with
optional LT_HAZE_WORLD filtering. It filters source-over textures only,
including resolved .spr frames; animated BSP material aliases are not
modified. Do not select all smoke or water textures globally for normal
gameplay. LT_HAZE_SOFTEN=0 and LT_HAZE_ALPHA=1 produce an identity comparison.
LT_HAZE_TRACE=1 reports selected textures and submitted sprite/particle draws
(including large/small classification). LT_PGTRACE=1 reports PolyGrid draws.
The original generic defaults (soften 3, opacity 0.65) apply only when
explicit generic selectors are provided.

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
