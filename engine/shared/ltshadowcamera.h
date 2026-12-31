#ifndef LT_SHADOW_CAMERA_H
#define LT_SHADOW_CAMERA_H

// A cinematic camera is refreshed every frame, not entered once. Capture
// the gameplay preference only at the first suppression, and restore only
// when this state actually owns a saved value. Neither a repeated Enter nor
// an unconditional camera cleanup can destroy the gameplay preference.
namespace LTShadowCamera
{
    class State
    {
    public:
        bool Suppress(int current)
        {
            if (!m_pending)
            {
                m_saved = current;
                m_pending = true;
            }
            return current != 0; // request a console write only if necessary
        }
        bool Restore(int& value)
        {
            if (!m_pending) return false;
            value = m_saved;
            m_pending = false;
            return true;
        }
    private:
        bool m_pending = false;
        int m_saved = 0;
    };

    // The menu and the performance presets write DrawShadows and
    // MaxModelShadows together. A saved 1/0 pair from an interrupted
    // cinematic is inconsistent with the user's selected Circular setting.
    // Normalize on Stage 8-enabled startup, never while rendering.
    inline bool RecoverStaleZero(float draw, float maxShadows)
    {
        return draw > 0.0f && maxShadows == 0.0f;
    }
}

#endif
