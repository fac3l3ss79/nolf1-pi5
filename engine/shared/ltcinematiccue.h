// Cinematic relocation/animation cue coordination. The explicit rule is
// opt-in; the tested bidirectional automatic recognition is on by default.
// No visibility override.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <sstream>
#include <string>
#include <utility>

namespace LTCinematicCue
{
    inline bool Equal(const std::string& a, const std::string& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::tolower(static_cast<unsigned char>(a[i])) !=
                std::tolower(static_cast<unsigned char>(b[i]))) return false;
        return true;
    }

    struct Rule
    {
        std::string actor, point, animation;
        bool Valid() const
        {
            return !actor.empty() && !point.empty() && !animation.empty();
        }
        static Rule Parse(const char* value)
        {
            if (!value) return {};
            std::string s(value);
            auto first = s.find(':');
            if (first == std::string::npos) return {};
            auto second = s.find(':', first + 1);
            if (second == std::string::npos || s.find(':', second + 1) != std::string::npos)
                return {};
            for (unsigned char c : s)
                if (std::isspace(c) || c == ';' || c == '"' || c == '=') return {};
            Rule r{s.substr(0, first), s.substr(first + 1, second - first - 1),
                   s.substr(second + 1)};
            return r.Valid() ? r : Rule{};
        }
        bool Matches(const std::string& name) const { return Valid() && Equal(actor, name); }

        // Match a complete single command, not a prefix or compound trigger.
        static bool Command(const std::string& text, const std::string& verb,
                            const std::string& arg)
        {
            std::istringstream input(text);
            std::string a, b, extra;
            return (input >> a >> b) && !(input >> extra) && Equal(a, verb) && Equal(b, arg);
        }
        bool Teleport(const std::string& text) const { return Command(text, "teleport", point); }
        bool Animate(const std::string& text) const { return Command(text, "animate", "anim=" + animation); }
    };

    enum class AutoMode { Off, Observe, Apply };
    inline AutoMode ParseAuto(const char* value)
    {
        if (!value) return AutoMode::Apply;
        if (Equal(value, "1")) return AutoMode::Apply;
        if (Equal(value, "trace")) return AutoMode::Observe;
        return AutoMode::Off;
    }

    // Extended matching stays on by default. First-camera deferral is
    // separately opt-in: an unpaired placement must not miss the first shot.
    inline bool DefaultEnabled(const char* value)
    {
        return !value || Equal(value, "1");
    }

    inline bool FirstShotEnabled(AutoMode mode, const char* value)
    {
        return mode == AutoMode::Observe ||
            (mode == AutoMode::Apply && value && Equal(value, "1"));
    }

    // Only atomic, named teleport commands; no coordinates, compound
    // triggers, or partial matches. The host resolves a real TeleportPoint.
    inline bool Identifier(const std::string& value)
    {
        if (value.empty()) return false;
        for (unsigned char c : value)
            if (!std::isalnum(c) && c != '_' && c != '-' && c != '.') return false;
        return true;
    }
    inline std::string TeleportPoint(const std::string& text)
    {
        std::istringstream input(text);
        std::string verb, point, extra;
        if (!(input >> verb >> point) || (input >> extra) ||
            !Equal(verb, "teleport") || !Identifier(point)) return {};
        return point;
    }
    inline std::string EntranceClip(const std::string& text)
    {
        std::istringstream input(text);
        std::string verb, token, clip;
        bool loop = false, interrupt = false;
        if (!(input >> verb) || !Equal(verb, "animate")) return {};
        while (input >> token)
        {
            if (token.size() > 5 && Equal(token.substr(0, 5), "anim=") && clip.empty())
            {
                clip = token.substr(5);
                if (!Identifier(clip)) return {};
            }
            else if (!loop && Equal(token, "loop=0")) loop = true;
            else if (!interrupt && (Equal(token, "interrupt=0") || Equal(token, "interrupt=1")))
                interrupt = true;
            else return {}; // reject ambient loops, complex/ambiguous commands
        }
        return clip;
    }

    using Vec3 = std::array<float, 3>;
    inline Vec3 Position(const float* v) { return {v[0], v[1], v[2]}; }
    inline double Distance(const Vec3& a, const Vec3& b)
    {
        const double x = double(a[0])-b[0], y = double(a[1])-b[1], z = double(a[2])-b[2];
        return std::sqrt(x*x+y*y+z*z);
    }

    // Camera direction uses LithTech's local +Z forward. Keep this independent
    // of renderer projection state (including mirror rendering).
    inline Vec3 Forward(const float* q)
    {
        const double x=q[0], y=q[1], z=q[2], w=q[3];
        const double n=x*x+y*y+z*z+w*w;
        if (!std::isfinite(n) || n < 1e-8) return {};
        return {float(2*(x*z+w*y)/n), float(2*(y*z-w*x)/n),
                float(1-2*(x*x+y*y)/n)};
    }
    inline double Depth(const Vec3& point, const Vec3& camera, const Vec3& forward)
    {
        return (double(point[0])-camera[0])*forward[0] +
               (double(point[1])-camera[1])*forward[1] +
               (double(point[2])-camera[2])*forward[2];
    }
    inline bool Parked(bool looping, int lengthMs, double elapsedMs)
    {
        // Do not relocate an actor in the middle of a non-looping action.
        // A completed one-shot can be a parked pose just like a loop.
        return looping || (lengthMs >= 0 && std::isfinite(elapsedMs) && elapsedMs >= lengthMs);
    }
    enum class EntranceKind { None, CameraCut, FirstCamera, BehindCamera };
    inline const char* KindName(EntranceKind kind)
    {
        switch(kind)
        {
        case EntranceKind::CameraCut: return "camera-cut";
        case EntranceKind::FirstCamera: return "first-camera";
        case EntranceKind::BehindCamera: return "behind-camera";
        default: return "none";
        }
    }

    // This is a conservative spatial test, not a visibility/frustum override.
    // It rejects ordinary moves, actors already close to the preceding shot,
    // and relocations not accompanied by a large camera cut towards the
    // destination. Dimensions are half-extents in the engine, scaled here
    // to an actor height. Invalid or implausible sizes fail open at the host.
    struct Shot
    {
        Vec3 origin{}, destination{}, previousCamera{};
        double height = 0;
        Vec3 previousForward{};
        bool previousLive = true;
        bool extended = false;
        bool Relocation() const
        {
            return std::isfinite(height) && height >= 32 && height <= 256 &&
                Distance(origin, destination) >= std::max(256.0, 4*height);
        }
        bool Candidate() const
        {
            return Relocation() && Distance(origin, previousCamera) >= 8*height;
        }
        bool Safe(const Vec3& camera) const
        {
            const double destinationDistance = Distance(destination, camera);
            const double originDistance = Distance(origin, camera);
            return destinationDistance <= 6*height && originDistance >= 8*height &&
                originDistance >= destinationDistance + 4*height;
        }
        bool Cut(const Vec3& camera) const
        {
            return Candidate() && Safe(camera) &&
                Distance(camera, previousCamera) >= 4*height &&
                Distance(previousCamera, destination) >= Distance(camera, destination) + 3*height;
        }
        bool Behind(const Vec3& camera, const Vec3& forward) const
        {
            // Centre of the old actor must be well behind the camera; centre
            // of the named point is in front and near. Never infer visibility
            // from distance alone when the camera stays put.
            return Relocation() &&
                std::abs(Distance(forward, Vec3{})-1.0) < 0.01 &&
                Depth(origin, camera, forward) <= -height &&
                Depth(destination, camera, forward) >= 0.25*height &&
                Distance(destination, camera) <= 6*height;
        }
        bool MayDefer() const
        {
            return Candidate() || (extended && previousLive &&
                                   Behind(previousCamera, previousForward));
        }
        EntranceKind Recognise(const Vec3& camera, const Vec3& forward) const
        {
            // First-camera activation has its own short deadline, even
            // when the initial camera also happens to be far from the player.
            if (extended && !previousLive && Candidate() && Safe(camera))
                return EntranceKind::FirstCamera;
            if (Cut(camera)) return EntranceKind::CameraCut;
            if (!extended) return EntranceKind::None;
            if (previousLive && Behind(previousCamera, previousForward) &&
                Behind(camera, forward) &&
                Distance(camera, previousCamera) <= 2*height &&
                Distance(previousForward, forward) <= 0.45)
                return EntranceKind::BehindCamera;
            return EntranceKind::None;
        }
        bool StillSafe(EntranceKind kind, const Vec3& camera, const Vec3& forward) const
        {
            return kind == EntranceKind::BehindCamera
                ? Behind(camera, forward) : Safe(camera);
        }
    };

    // A preceding atomic ANIMATE may be delivered before its TELEPORT.
    // Retain it only for the next trigger on this actor in the same server
    // tick, from the same sender. Do not delay the animation message itself.
    struct RecentAnimate
    {
        std::string clip;
        std::uint64_t frame = 0;
        std::uintptr_t sender = 0;
        bool selected = false;
        double start = 0;

        bool Current(std::uint64_t serial) const
        {
            return !clip.empty() && frame == serial;
        }
        bool Matches(std::uint64_t serial, std::uintptr_t source) const
        {
            return Current(serial) && sender == source;
        }
        void Remember(const std::string& text, std::uint64_t serial, std::uintptr_t source)
        {
            *this = RecentAnimate{};
            clip = EntranceClip(text);
            frame = serial;
            sender = source;
        }
        bool Select(const std::string& actual, double when)
        {
            if (clip.empty() || !Equal(clip, actual))
            {
                *this = RecentAnimate{};
                return false;
            }
            selected = true;
            start = when;
            return true;
        }
    };

    struct Pending
    {
        std::string command, point, expectedClip;
        double queued = 0, deadline = 0, start = 0;
        bool armed = false;
        bool selected = false;
        bool automatic = false;
        bool observing = false;
        bool qualified = false;
        bool animationFirst = false;
        RecentAnimate recent;
        Shot shot;
        EntranceKind kind = EntranceKind::None;

        bool Active() const { return !command.empty(); }
        void Defer(const std::string& text, double now)
        {
            *this = Pending{};
            command = text;
            queued = now;
            deadline = now + 2.5;
        }
        void BeginAuto(const std::string& text, const std::string& destination,
                       double now, const Shot& s, AutoMode mode)
        {
            Defer(text, now);
            point = destination;
            shot = s;
            automatic = true;
            observing = mode == AutoMode::Observe;
        }
        bool Confirm(const Vec3& camera, const Vec3& forward = {})
        {
            if (!automatic || !Active()) return false;
            kind = shot.Recognise(camera, forward);
            if (kind == EntranceKind::None) return false;
            qualified = true;
            // New heuristic cases are deliberately shorter than the proven
            // cut-based cue: they must be paired with a prompt ANIMATE.
            if (kind != EntranceKind::CameraCut) deadline = queued + 0.85;
            return true;
        }
        bool StillSafe(const Vec3& camera, const Vec3& forward) const
        {
            return shot.StillSafe(kind, camera, forward);
        }
        bool Arm(const Rule& rule, const std::string& text)
        {
            if (!Active() || !rule.Animate(text)) return false;
            expectedClip = rule.animation;
            armed = true;
            return true;
        }
        bool ArmAuto(const std::string& text)
        {
            if (!Active() || !automatic || armed) return false;
            const std::string clip = EntranceClip(text);
            if (clip.empty()) return false;
            expectedClip = clip;
            armed = true;
            return true;
        }
        bool ArmRecent(const RecentAnimate& before, std::uint64_t frame, std::uintptr_t sender)
        {
            if (!Active() || !automatic || armed || !shot.extended ||
                !before.Matches(frame, sender)) return false;
            expectedClip = before.clip;
            armed = true;
            animationFirst = true;
            if (before.selected) Select(before.clip, before.start);
            return true;
        }
        bool Select(const std::string& clip, double when)
        {
            if (!Active() || !armed || !Equal(clip, expectedClip)) return false;
            selected = true;
            start = when;
            return true;
        }
        bool Select(const Rule&, const std::string& clip, double when)
        {
            return Select(clip, when);
        }
        const char* ReleaseReason(double now, double animNow, bool camera) const
        {
            if (!Active()) return nullptr;
            if (!camera) return "camera-ended";
            if ((!automatic || qualified) && selected && animNow >= start && (!automatic || now <= deadline))
                return "animation-start";
            if (now >= deadline) return "timeout";
            // An animation-first pair should select promptly, not stall an
            // unrelated placement while waiting for an interrupted command.
            if (automatic && animationFirst && !selected && now >= queued + 0.35)
                return "no-animation-selection";
            // For a new, less certain kind of entrance, require prompt
            // evidence of the matching command. Avoid holding unrelated
            // scripted placements for the full selection deadline.
            if (automatic && qualified && !armed &&
                kind != EntranceKind::CameraCut && now >= queued + 0.35)
                return "no-animation-command";
            return nullptr;
        }
        bool SuppressFade() const { return Active() && selected && !observing &&
                                           (!automatic || qualified); }
        std::string Take()
        {
            std::string text = std::move(command);
            *this = Pending{};
            return text;
        }
    };
}
