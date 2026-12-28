# Stage 7 — GLES texture filtering and anti-aliasing

The GLES renderer now honors `LT_ANISO=1..16` (clamped to the driver's
reported maximum; unsupported drivers retain 1x) for mipmapped base textures.
`LT_NOTRILINEAR=1` selects bilinear mip filtering; unset or 0 selects
trilinear mip filtering. Single-level textures, cutouts, environment maps,
lightmaps, skinning data, UI and reflection textures keep their own samplers.
The cutout alpha test and transparent-particle blend rules are unchanged.

`LT_MSAA=1` (default) remains the fast single-sample path; 2, 4 or 8 request
multisample rendering. The actual count is the greatest supported count not
exceeding the request, shared by RGBA8 and depth24 renderbuffers. The main 3D
scene, walk and offscreen targets resolve into a normal texture. Reflections
and interface compositing stay single-sample. Failed allocation falls back to
single-sample rendering. MSAA smooths geometry edges, not alpha-tested textures.

For a Pi 5 try:

    LT_ANISO=4 LT_NOTRILINEAR=0 LT_MSAA=4 ./run-rpi5.sh

Use the launcher as usual with its game-data arguments. For best FPS use
`LT_MSAA=1 LT_ANISO=2` and compare at the same internal 3D resolution. 4x
MSAA costs GPU bandwidth and memory; it is deliberately not enabled by default.
Look for [GLES-QUALITY] at startup and when allocating a multisample target.

Asset-free smoke test:

    SDL_VIDEODRIVER=offscreen LT_MSAA=4 ./engine/linux/test-gles.sh

Set LT_EXPECT_MSAA=4 only on hardware known to support 4x; the smoke test
checks fractional geometry-edge coverage, sampler mode and existing render
paths. On a driver supporting 4x anisotropy, LT_ANISO=4 LT_EXPECT_ANISO=4
also verifies the anisotropic sampler parameter.
