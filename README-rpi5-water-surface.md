# Permanent training-pool water surface (Linux/Raspberry Pi)

The validated W2b correction is now automatic for the ordinary-blend
training-pool PolyGrid using the exact sprite Spr/Spr0031.spr (source or
draw identity) in Worlds/t05s01. No launcher variables are required.

The installed frame and mip levels supply the RGB and texture detail.
Only the private cached coverage variant is remapped, with texture
coverage = 0.55 + 0.45 * sourceAlpha and a draw weight of authored object
alpha times 1.90, capped at 0.85 and quantised to 8 bits.

The fixed UV repeat multiplier is 3.0 and added motion rate is 1.0.
The existing authored pan/scale animation, grid aspect, wrapped game
clock, and gentle vertex UV warp are unchanged from the successful
W2-Complete trial. Motion still respects the engine-wide sprite-animation
setting. Both sides of the sheet are drawn, with the existing depth test
and no depth write.

The Pi trace confirmed object alpha 0.400, draw alpha 0.761, texture
coverage 178..224 (mean 203.3/255), active heights/UV motion, and the GPU
path on both sides of the water surface. All water-specific environment
overrides and the legacy water-as-smoke comparison are removed. A single
confirmation per world load replaces the temporary water diagnostic logs.
No extra draw pass, mesh subdivision or per-frame texture upload is added.
If the installed texture cannot be resolved, the usual texture path remains
the safety fallback. Other water grids, the indoor smoke correction,
glass reflections and non-Linux rendering are unchanged.

Run normally:
```sh
./run-rpi5.sh "$HOME/Jogos/No One Lives Forever" 2>&1 | tee "$HOME/nolf-water-default.log"
grep -F '[WATER] permanent' "$HOME/nolf-water-default.log"
```

Tests (no game installation needed):
```sh
c++ -std=c++17 -O2 engine/linux/test-water-polygrid.cpp engine/render/lt3d.cpp -o /tmp/water-test
/tmp/water-test
c++ -std=c++17 -O2 engine/linux/test-haze-calibration.cpp engine/render/lt3d.cpp -o /tmp/haze-test
/tmp/haze-test
python3 engine/linux/test-haze-room-gles.py
```
