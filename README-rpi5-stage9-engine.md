# Stage 9 — shared LithTech transform compatibility

Standalone against the Raspberry Pi 5 port at 7d43a56. No other stage is
required. This is a focused engine-correctness patch, not a claim that every
unimplemented LithTech interface now works.

- Implements ILTTransform ToMatrix, FromMatrix, Inverse, Multiply and
  Difference using the existing SDK quaternion and matrix conventions.
- Makes the base Get, Set, GetPos and GetRot methods real too, without
  changing the existing host overrides. Both host implementations inherit
  the new operations. The stub generator is updated to preserve this wiring.
- Implements the legacy ILTCSBase GetRotationVectorsFromMatrix on both
  client and server, in the documented up/right/forward argument order.
- Difference computes inverse(parent) * global. The existing game's
  ServerMark attachment code uses it to convert a world-space mark into
  a moving object's local coordinate frame (e.g. marks on rotating doors).
  This fixes an unimplemented transform call, not the mark renderer itself.
- Implements the two client server-console mirror accessors against the
  existing in-process server's console. Missing floats return LT_NOTFOUND
  without changing the caller's fallback (e.g. the projectile speed multiplier);
  strings are bounded and null-terminated, with LT_OVERFLOW on truncation.
- Aliased outputs are supported. Invalid, non-finite or non-rigid matrices
  return LT_INVALIDPARAMS with a defined identity output, since LTransform
  cannot represent scaling or reflections.

Asset-free test (no SDL, display or game files):

    ./engine/linux/test-transform.sh

This patch does not attempt to implement object-on-object collision,
threaded loading screens, multiplayer, legacy multimedia or all Win32 APIs.
It adds no rendering pass or per-frame work to unrelated systems.
