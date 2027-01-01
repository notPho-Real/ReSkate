#pragma once
#include "control_program.h"
#include "landing_pitch.h"
#include <string_view>

// One turn of the horizontal velocity while both trucks are down: a push off a
// wall, a kick turn, a stop. It never adds speed, and the vertical motion stays
// with the game. The caller picks the direction, the simulation does the rest.
namespace dingosdk::ground_motion {
using Vector=std::array<float,3>;
inline constexpr float drift=.35f;             // The live velocity may differ this much from the read one.
inline constexpr std::uint64_t longest_press=1500,longest_wait=150;
inline constexpr float slowest=.5f;
// The writer's checks that only say that this step was the wrong moment. Nothing
// was written, so the press may have the next step as well (AC375).
inline bool passing(std::string_view refusal) noexcept {
    return refusal=="writer_busy" || refusal=="rolling_changed" || refusal=="contact_changed";
}
inline float speed(const Vector& v) noexcept {return std::hypot(v[0],v[2]);}
inline bool rolling(const skater_control::Frame& frame) noexcept {
    return frame.valid && !frame.airborne && !frame.rail_family && frame.state==100 && frame.mode==1 && frame.contacts==0xc000;
}
inline bool allowed(const Vector& wanted,const Vector& now) noexcept {
    return landing_pitch::known(wanted) && landing_pitch::known(now) && wanted[1]==0 && std::abs(now[1])<1 &&
        speed(now)>=slowest && speed(wanted)<=speed(now)+.05f;
}
// Every body moves by the same change. The wheels also have to turn the other
// way round, or they would brake the board they stand under. `keep_spin` leaves
// that to the ground, should the game mind it.
template<std::size_t N>
bool stage(const control_program::AirMotionExecution& e,const Vector& position,std::array<Vector,N>& velocities,
        std::array<Vector,N>& spins,std::size_t count,std::size_t wheels) noexcept {
    if(!count || count>N || wheels>=count || !rolling(e.frame) || e.source.step!=e.frame.physics_step)return false;
    const auto live=velocities[0];
    for(unsigned k=0;k<3;++k)
        if(!(std::abs(live[k]-e.source.velocity[k])<drift) || !(std::abs(position[k]-e.source.position[k])<.25f))return false;
    auto wanted=e.request.velocity;
    if(!allowed(wanted,e.source.velocity))return false;
    const float before=speed(live);
    if(before<slowest)return false;
    // The read speed was the limit. Now the live one is.
    const float scale=std::min(1.f,before/std::max(speed(wanted),.001f));
    wanted[0]*=scale;wanted[2]*=scale;
    const float turned=(wanted[0]*live[0]+wanted[2]*live[2])/(before*before);
    const float dx=wanted[0]-live[0],dz=wanted[2]-live[2];
    auto next=velocities;auto turning=spins;
    for(std::size_t i=0;i<count;++i) {
        next[i][0]+=dx;next[i][2]+=dz;
        if(i<wheels && !e.keep_spin)for(float& s:turning[i])s*=turned;
        if(!landing_pitch::known(next[i]) || !landing_pitch::known(turning[i]))return false;
    }
    velocities=next;spins=turning;
    return true;
}
}
