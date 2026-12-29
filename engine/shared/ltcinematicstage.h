#ifndef LT_CINEMATIC_STAGE_H
#define LT_CINEMATIC_STAGE_H

namespace LTCinematicStage
{
    // Only explicit long relocations of visible cinematic actors whose
    // old pose is parked (looping or completed) qualify. Camera activation
    // is not a prerequisite for arming: a script can relocate an actor
    // before it makes the new camera live in the very same update.
    inline bool ShouldArm(bool cinematic, bool visible, bool looping,
                          bool completed, float distanceSquared)
    {
        return cinematic && visible && (looping || completed) &&
               distanceSquared > 256.0f * 256.0f;
    }

    // Keep an armed hold observable by the animation code independently
    // of camera state. Only the renderer's hiding rule requires a camera.
    inline bool Pending(float until, float now) { return until > now; }
    inline bool ShouldHide(float until, float now, bool cameraLive)
    {
        return Pending(until, now) && cameraLive;
    }
}

#endif
