// Build independently: c++ -std=c++17 -Iengine/shared engine/linux/test-cinematic-cue.cpp -o /tmp/cue-test
#include "ltcinematiccue.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace LTCinematicCue;
    assert(!Rule::Parse(nullptr).Valid());
    assert(!Rule::Parse("actor:point").Valid());
    assert(!Rule::Parse("actor::clip").Valid());
    assert(!Rule::Parse("actor:point:clip:other").Valid());
    assert(!Rule::Parse("actor:point:clip;other").Valid());
    const Rule r = Rule::Parse("moroccan1:m1tp:RunTired");
    assert(r.Matches("Moroccan1"));
    assert(!r.Matches("moroccan2"));
    assert(r.Teleport("TELEPORT m1tp"));
    assert(!r.Teleport("teleport m1tp; remove"));
    assert(!r.Teleport("teleport m1tp extra"));
    assert(!r.Teleport("teleport other"));
    assert(r.Animate("animate anim=RunTired"));
    assert(!r.Animate("animate anim=Idle"));
    Pending p;
    assert(!p.Active());
    assert(!p.ReleaseReason(627.690, 627.690, true));
    p.Defer("teleport m1tp", 627.690);
    assert(p.Active());
    assert(!p.Select(r, "RunTired", 629.105)); // command not received yet
    assert(!p.ReleaseReason(628.859, 628.859, true));
    assert(!p.Arm(r, "animate anim=Idle"));
    assert(p.Arm(r, "animate anim=RunTired"));
    assert(!p.Select(r, "Idle", 629.105));
    assert(p.Select(r, "RunTired", 629.105));
    assert(!p.ReleaseReason(629.097, 629.097, true));
    assert(std::string(p.ReleaseReason(629.142, 629.142, true)) == "animation-start");
    assert(p.Take() == "teleport m1tp");
    assert(!p.Active() && !p.armed && !p.selected);
    p.Defer("teleport m1tp", 1.0);
    assert(std::string(p.ReleaseReason(3.5, 3.5, true)) == "timeout");
    assert(p.Take() == "teleport m1tp");
    p.Defer("teleport m1tp", 1.0);
    assert(std::string(p.ReleaseReason(1.1, 1.1, false)) == "camera-ended");
    p.Take();
    p.Defer("teleport m1tp", 1.0);
    assert(p.Arm(r, "animate anim=RunTired"));
    assert(p.Select(r, "RunTired", 1.2));
    assert(!p.ReleaseReason(1.3, 1.1, true)); // paused main animation
    assert(std::string(p.ReleaseReason(3.5, 1.1, true)) == "timeout");
    assert(ParseAuto(nullptr) == AutoMode::Apply);
    assert(ParseAuto("0") == AutoMode::Off);
    assert(ParseAuto("1") == AutoMode::Apply);
    assert(ParseAuto("TRACE") == AutoMode::Observe);
    assert(ParseAuto("") == AutoMode::Off);
    assert(ParseAuto("invalid") == AutoMode::Off);
    assert(DefaultEnabled(nullptr) && DefaultEnabled("1"));
    assert(!DefaultEnabled("0") && !DefaultEnabled("") && !DefaultEnabled("invalid"));
    assert(!FirstShotEnabled(ParseAuto(nullptr), nullptr));
    assert(!FirstShotEnabled(ParseAuto("1"), nullptr));
    assert(FirstShotEnabled(ParseAuto("1"), "1"));
    assert(!FirstShotEnabled(ParseAuto("1"), "0"));
    assert(!FirstShotEnabled(ParseAuto("0"), nullptr));
    assert(!FirstShotEnabled(ParseAuto("0"), "1"));
    assert(FirstShotEnabled(ParseAuto("trace"), nullptr));
    assert(FirstShotEnabled(ParseAuto("trace"), "0")); // preserve diagnostic coverage

    assert(TeleportPoint("TELEPORT my_point") == "my_point");
    assert(TeleportPoint("teleport 1 2 3").empty());
    assert(TeleportPoint("teleport my_point; remove").empty());
    assert(TeleportPoint("teleport my_point extra").empty());
    assert(EntranceClip("animate anim=Entrance") == "Entrance");
    assert(EntranceClip("ANIMATE interrupt=1 anim=Entrance loop=0") == "Entrance");
    assert(EntranceClip("animate anim=Idle loop=1").empty());
    assert(EntranceClip("animate anim=Run; remove").empty());
    assert(EntranceClip("animate anim=Run anim=Other").empty());
    assert(EntranceClip("animate loop=0").empty());

    // Recorded positions from the user's successful entrance repro.
    const Shot repro{{-2440,-459,-6992}, {-3784,-456,-7440},
                     {-5273.974f,-358,-6770.072f}, 106.0};
    const Vec3 cut{-3884,-405,-7441};
    assert(repro.Candidate() && repro.Cut(cut));
    assert(!repro.Cut(repro.previousCamera)); // no camera cut
    assert(!repro.Cut({-10000,0,0})); // unrelated camera
    Shot shortMove = repro;
    shortMove.destination = {-2441,-459,-6992};
    assert(!shortMove.Candidate());
    Shot priorVisible = repro;
    priorVisible.previousCamera = {-2450,-459,-6992};
    assert(!priorVisible.Candidate()); // actor was already close to the camera
    Shot badSize = repro;
    badSize.height = 0;
    assert(!badSize.Candidate());

    // Auto pattern is independent of actor/point/clip names.
    Pending a;
    a.BeginAuto("teleport another_point", "another_point", 593.479, repro, AutoMode::Apply);
    assert(a.Active() && a.automatic && !a.qualified && !a.observing);
    assert(!a.Confirm(repro.previousCamera));
    assert(!a.Select("Entrance", 594.930));
    assert(a.Confirm(cut));
    assert(a.ArmAuto("animate anim=Entrance"));
    assert(!a.ArmAuto("animate anim=Other")); // another command must fail open
    assert(!a.Select("Idle", 594.930));
    assert(a.Select("Entrance", 594.930));
    assert(!a.ReleaseReason(594.892, 594.892, true));
    assert(std::string(a.ReleaseReason(594.931, 594.931, true)) == "animation-start");
    assert(a.SuppressFade());
    assert(a.Take() == "teleport another_point");
    assert(!a.Active() && !a.SuppressFade());

    // Observe mode never suppresses a fade. Independent actors do not share
    // pending clips or deadlines.
    Pending observer, other;
    observer.BeginAuto("teleport point1", "point1", 1.0, repro, AutoMode::Observe);
    other.BeginAuto("teleport point2", "point2", 1.1, repro, AutoMode::Apply);
    assert(observer.Confirm(cut) && other.Confirm(cut));
    assert(observer.ArmAuto("animate anim=Enter"));
    assert(other.ArmAuto("animate anim=Run"));
    assert(!other.Select("Enter", 1.4));
    assert(observer.Select("Enter", 1.5));
    assert(!observer.SuppressFade());
    assert(other.Select("Run", 1.6));
    assert(std::string(observer.ReleaseReason(1.51, 1.51, true)) == "animation-start");
    observer.Take();
    assert(other.Active() && other.SuppressFade());
    assert(std::string(other.ReleaseReason(1.55, 1.55, false)) == "camera-ended");
    other.Take();
    other.BeginAuto("teleport point", "point", 1.0, repro, AutoMode::Apply);
    assert(other.Confirm(cut));
    assert(std::string(other.ReleaseReason(3.51, 3.51, true)) == "timeout");
    other.Take();
    other.BeginAuto("teleport point", "point", 1.0, repro, AutoMode::Apply);
    assert(other.ArmAuto("animate anim=Entrance"));
    assert(other.Select("Entrance", 1.3));
    assert(!other.ReleaseReason(1.4, 1.4, true)); // shot not confirmed
    assert(!other.SuppressFade());
    assert(std::string(other.ReleaseReason(3.51, 3.51, true)) == "timeout");

    // Previous stationary-camera trace: actor moved about 582 units from
    // behind the camera. Direction is an approximation consistent with
    // the recorded signed clip depths (not a captured camera quaternion).
    const Vec3 direction{-0.09f, 0.0f, -0.99594f};
    Shot sameShot{{-3024,45,1024}, {-2528,64,720},
                  {-2456,84,825}, 106.0, direction, true, true};
    assert(!sameShot.Candidate());
    assert(sameShot.MayDefer());
    assert(sameShot.Recognise(sameShot.previousCamera, direction) == EntranceKind::BehindCamera);
    assert(sameShot.Recognise(sameShot.previousCamera, {0,0,1}) == EntranceKind::None);
    assert(!sameShot.Behind(sameShot.previousCamera, {}));
    Shot disabled = sameShot;
    disabled.extended = false;
    assert(!disabled.MayDefer());
    assert(disabled.Recognise(disabled.previousCamera, direction) == EntranceKind::None);
    Shot visibleOld = sameShot;
    visibleOld.origin = {-3024,45,600}; // in front, not behind
    assert(!visibleOld.Behind(visibleOld.previousCamera, direction));

    // First-camera activation: a nearby previous player view is not a
    // camera cut. The old actor was parked well outside both views.
    Shot first{{-2048,-331,448}, {2912,-128,-2944},
               {2700,-140,-2700}, 106.0, {}, false, true};
    const Vec3 firstView{2772,-133,-2962};
    assert(first.MayDefer() && !first.Cut(firstView));
    assert(first.Recognise(firstView, direction) == EntranceKind::FirstCamera);
    Shot notFirst = first;
    notFirst.previousLive = true;
    assert(notFirst.Recognise(firstView, direction) == EntranceKind::None);
    assert(first.Recognise({-3000,0,0}, direction) == EntranceKind::None);
    assert(Parked(true, -1, 0));
    assert(Parked(false, 500, 1000));
    assert(!Parked(false, 500, 499));
    assert(!Parked(false, -1, 1000));
    float identity[4] = {0,0,0,1};
    assert(Forward(identity) == (Vec3{0,0,1}));
    const float yaw[4] = {0,0.70710678f,0,0.70710678f};
    assert(Distance(Forward(yaw), {1,0,0}) < 0.001);
    const float invalid[4] = {0,0,0,0};
    assert(Forward(invalid) == Vec3{});

    Pending extension;
    extension.BeginAuto("teleport p", "p", 10.0, first, AutoMode::Apply);
    assert(extension.Confirm(firstView, direction));
    assert(extension.kind == EntranceKind::FirstCamera);
    assert(extension.ArmAuto("animate anim=Run"));
    assert(extension.Select("Run", 10.4));
    assert(extension.StillSafe(firstView, direction));
    assert(!extension.ReleaseReason(10.3, 10.3, true));
    assert(std::string(extension.ReleaseReason(10.4, 10.4, true)) == "animation-start");
    extension.Take();
    extension.BeginAuto("teleport p", "p", 20.0, sameShot, AutoMode::Apply);
    assert(extension.Confirm(sameShot.previousCamera, direction));
    assert(extension.StillSafe(sameShot.previousCamera, direction));
    assert(!extension.StillSafe(sameShot.previousCamera, {0,0,1}));
    assert(!extension.ReleaseReason(20.30, 20.30, true));
    assert(std::string(extension.ReleaseReason(20.36, 20.36, true)) == "no-animation-command");
    assert(extension.ArmAuto("animate anim=Walk"));
    assert(std::string(extension.ReleaseReason(20.86, 20.86, true)) == "timeout");

    // Actual reverse-order repro: ANIMATE and TELEPORT arrived in one
    // tick, then the model selected WalkStop in the following tick.
    RecentAnimate before;
    before.Remember("animate anim=WalkStop", 42, 0);
    assert(before.Matches(42, 0));
    assert(!before.Matches(43, 0));
    assert(!before.Matches(42, 55));
    Pending reverse;
    reverse.BeginAuto("teleport atp1", "atp1", 2802.659, sameShot, AutoMode::Apply);
    assert(reverse.ArmRecent(before, 42, 0));
    assert(reverse.animationFirst && !reverse.selected);
    assert(reverse.Confirm(sameShot.previousCamera, direction));
    assert(!reverse.ReleaseReason(2802.660, 2802.660, true));
    assert(!reverse.Select("WrongClip", 2802.696));
    assert(reverse.Select("WalkStop", 2802.696));
    assert(std::string(reverse.ReleaseReason(2802.696, 2802.696, true)) == "animation-start");
    assert(reverse.SuppressFade());
    reverse.Take();

    // Selection may already have occurred during the first trigger.
    assert(before.Select("walkstop", 2802.859));
    reverse.BeginAuto("teleport atp1", "atp1", 2802.659, sameShot, AutoMode::Apply);
    assert(reverse.ArmRecent(before, 42, 0));
    assert(reverse.selected);
    assert(!reverse.ReleaseReason(2802.860, 2802.860, true)); // not yet qualified
    assert(reverse.Confirm(sameShot.previousCamera, direction));
    assert(!reverse.ReleaseReason(2802.858, 2802.858, true));
    assert(std::string(reverse.ReleaseReason(2802.860, 2802.860, true)) == "animation-start");
    reverse.Take();

    // An unselected reverse pair times out promptly; ordinary forward
    // cues retain their existing deadlines.
    before.Remember("animate anim=WalkStop", 42, 0);
    reverse.BeginAuto("teleport atp1", "atp1", 30.0, sameShot, AutoMode::Apply);
    assert(!reverse.ArmRecent(before, 43, 0));
    assert(!reverse.ArmRecent(before, 42, 1));
    assert(reverse.ArmRecent(before, 42, 0));
    assert(reverse.Confirm(sameShot.previousCamera, direction));
    assert(!reverse.ReleaseReason(30.34, 30.34, true));
    assert(std::string(reverse.ReleaseReason(30.36, 30.36, true)) == "no-animation-selection");
    reverse.Take();
    assert(!reverse.recent.Current(42));
    assert(!before.Select("Other", 31.0));
    assert(!before.Current(42));
    before.Remember("animate anim=WalkStop loop=1", 42, 0);
    assert(!before.Current(42));
    before.Remember("animate anim=WalkStop; remove", 42, 0);
    assert(!before.Current(42));
    before.Remember("animate anim=WalkStop", 42, 0);
    before.Remember("IDLE", 42, 0);
    assert(!before.Current(42));
    before.Remember("animate anim=WalkStop", 42, 0);
    reverse.BeginAuto("teleport atp1", "atp1", 30.0, disabled, AutoMode::Apply);
    assert(!reverse.ArmRecent(before, 42, 0));
    reverse.Take();
    reverse.BeginAuto("teleport atp1", "atp1", 30.0, sameShot, AutoMode::Observe);
    assert(reverse.ArmRecent(before, 42, 0));
    assert(reverse.Confirm(sameShot.previousCamera, direction));
    assert(reverse.Select("WalkStop", 30.05));
    assert(!reverse.SuppressFade());

    std::cout << "cinematic cue tests passed\n";
}
