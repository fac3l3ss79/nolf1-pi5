# Stage 8 — positional audio and environmental DSP

This extends the existing SDL2 stereo mixer. No OpenAL, proprietary middleware,
or additional audio library is needed; SDL and mpg123 remain unchanged.

- The original distance rolloff and constant-power pan remain. Stereo **3D**
  recordings are interpreted as point sources (downmixed before panning).
  Local and non-directional ambient stereo recordings retain both channels.
- Linear interpolation improves playback of 11025/22050 Hz assets and
  fractional pitches, including wraparound at a looping sound's end.
  Gains and low-pass transitions are smoothed. The summation is done before
  int16 clipping; music remains independent of environmental effects.
- A stereo software reverberator uses the game's authored room volume,
  first-reflection time, decay and damping. NOLF already samples room
  geometry and chooses acoustic presets, but previously the legacy
  SetReverbProperties function pointer did not reach the mixer.
  The capability bit and both legacy client reverb calls are now wired.
  Only sounds marked PLAYSOUND_REVERB contribute to the wet bus.
  The underwater room type also muffles eligible sounds.
- The sound-manager occlusion and obstruction methods now apply a
  caller-supplied attenuation and low-pass level. They do not automatically
  raycast every sound against level geometry.
- The mixer serializes its short voice-state operations against rendering,
  so game-thread updates cannot change sample pointers mid-buffer.
  Delay lines are allocated in advance and the callback uses fixed scratch.

The software DSP is enabled by default. It honors the in-game
`ReverbLevel` setting. To observe room changes:

    LT_AUDIO_TRACE=1 ./run-rpi5.sh "/path/to/NOLF GOTY"

To compare against a dry mix (also disables occlusion/obstruction and the
underwater filter):

    LT_AUDIO_ENV=0 ./run-rpi5.sh "/path/to/NOLF GOTY"

Startup prints [SOUND-DSP] with the capability state. With audio tracing,
room parameters are emitted when the game updates them. A zero wet level is
valid; rooms will sound dry when the game requests that.

This is a low-cost stereo approximation, not the original EAX implementation,
HRTF/binaural audio, automatic per-sound wall occlusion, or doppler. Named EAX
filters and hardware providers remain unsupported. Special drugged/dizzy
presets are not individually emulated. The authored numerical room
parameters are used rather than guessed replacements. Use the same game
data, renderer and internal resolution for before/after comparisons.

Asset-free tests (no sound card):

    ./engine/linux/test-audio-dsp.sh

SDL audio and MP3 tests (dummy devices; requires ffmpeg):

    ./engine/linux/test-platform.sh

For manual testing: compare a dry outdoor space with a small interior and a
large hall, move/turn next to a looping sound, check underwater audio, and
verify the music, dialogue and pause menu still behave correctly. If there are
new clicks, high CPU load, or excessive reverb, compare with LT_AUDIO_ENV=0.
