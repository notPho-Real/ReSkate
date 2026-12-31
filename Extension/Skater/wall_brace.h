#pragma once
#include "control_program.h"
#include "transfer_guide.h"

// A wall ride started close to its wall touches it first. In AC325 the rider jumped
// .3 m from one, Y came 30 ms after takeoff, and the game chose its wipeout on the very
// next physics step. A ride needs three steps and the end of the jump's own pop, so it
// was never in time. Where the touch cost nothing (the tapped try of the same round)
// the ride began .3 s later and landed. So withhold that wipeout, for a press that is
// down or just let go, beside the wall that the caller measured, and only in a jump.
// AC327 fell the same way with the button a moment later: the wipeout is chosen in the step
// the board stops. A caller may ask for that touch to be forgiven too (unpressed), once for
// each jump and for no longer than any other shield.
namespace dingosdk::wall_brace {
using Vector=std::array<float,3>;
inline constexpr std::uint64_t longest_arm_ms=500; // The caller measures the wall again.
inline constexpr std::uint64_t tap_ms=333;         // A tap counts this long.
inline constexpr float behind=-.35f,beside=1.20f;  // The measured wheel, out from the wall.
inline constexpr float around=4.f;                 // Metres from the measured place.
// Another landing's or ride's sequence is a plain press number.
inline constexpr std::uint64_t mark=std::uint64_t{1}<<63;
inline bool finite(const Vector& v) noexcept {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
inline bool valid(const Vector& point,const Vector& out) noexcept {
    return finite(point) && finite(out) && out[1]==0 && std::abs(std::hypot(out[0],out[2])-1.f)<.01f;
}
inline bool near_wall(const Vector& p,const Vector& point,const Vector& out) noexcept {
    if(!finite(p))return false;
    const Vector d{p[0]-point[0],p[1]-point[1],p[2]-point[2]};
    const float away=d[0]*out[0]+d[2]*out[2];
    return away>behind && away<beside && std::hypot(d[0],d[1],d[2])<around;
}
struct State {
    control_program::WallBrace request{};
    std::uint64_t pressed_at{},raised{};
    std::uint64_t beside_from{}; // This jump's first time beside the wall.
    // The shield's sequence while a touch is forgiven, or zero.
    std::uint64_t covers(const skater_control::Frame& frame,const Vector& p,bool down,std::uint64_t now) noexcept {
        const bool jump=frame.valid && !frame.rail_family && frame.mode<=2 &&
            (frame.state==103 || (frame.airborne && (frame.state==200 || frame.state==201)));
        if(!jump || now>=request.valid_until || !near_wall(p,request.point,request.out))return 0;
        if(pressed_at && now>=pressed_at && (down || now-pressed_at<=tap_ms))return mark|pressed_at;
        if(!request.unpressed)return 0;
        if(!beside_from)beside_from=now;
        return mark|beside_from;
    }
};
}
