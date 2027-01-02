#pragma once
#include "control_program.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <string>

// A rolling board and a low step across its way, such as a kerb.
// The game hops such a step by itself (state 605), but it starts late. Its physics run 30 times a
// second, so at 7 m/s the board moves .23 m between two steps, and the hop begins one step before the
// front wheels are there. AC453, 35 rides at an 11 cm kerb: the front wheels met its face in all of
// them, 7.0 m/s became 4.2 and then 2.3 before the game gave 6.5 back, and in the 6 rides that began
// the hop 1 to 3 cm earlier it never did. So lift the whole board in the steps before its front is
// there, hold it until the back wheels are past the edge, and keep the level speed it came with.
// The caller measures the step ahead (wall_brace.h does the same for a wall). Nothing here adds speed.
namespace dingosdk::step_up {
using Vector=std::array<float,3>;
inline constexpr std::uint64_t longest_arm_ms=600;  // The caller measures the step again.
inline constexpr std::uint64_t longest_lift_ms=1300; // At the slowest speeds below.
// Metres. What counts as a ledge is the caller's to say. A street kerb is up to .203, and a road
// that climbs towards it rises on from where the lift starts, 1.3 m before at 7 m/s. The caller
// names that with it, since the lift aims from there.
inline constexpr float lowest=.015f,highest=.32f;
inline constexpr float slowest=1.f;                 // m/s over the ground.
inline constexpr float nearing=.5f;                 // Of it straight at the face.
inline constexpr float shallow=.085f;               // And this part of the whole speed, 5 degrees.
inline constexpr float glancing=.25f;               // Below this part he rides beside it, 14 degrees.
inline constexpr float front=.42f;                  // The board's middle to its nose.
inline constexpr float wheels=.24f;                 // And to the front of its front wheels (AC453: .21).
// Almost along the step its side comes first. AC495: on a slide along a kerb, 11 of 11 rides, the
// board's middle stayed .12 m from the face.
inline constexpr float side=.12f;
inline constexpr float spare=.03f;                  // Room between the lifted side and the face.
inline constexpr float clear=.02f;                  // Above the top while it passes the edge.
inline constexpr float fastest=4.5f;                // m/s up. A lift that needs more comes too late.
inline constexpr float popped=1.5f;                 // m/s up beyond ours: somebody jumped.
inline constexpr const char* too_far="the step is still too far away";
inline constexpr int soft=3;                        // Steps a lift may take.
inline float level(const Vector& v) noexcept {return std::hypot(v[0],v[2]);}
inline bool finite(const Vector& v) noexcept {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
inline bool valid(const control_program::StepUp& r) noexcept {
    return finite(r.point) && finite(r.out) && r.out[1]==0 && std::abs(level(r.out)-1.f)<.01f &&
        r.rise>=lowest && r.rise<=highest;
}
// A truck on the ground. One is enough: a Manual goes on across a kerb. The game's own hop (605)
// begins with the wheels still down, and it is not too late to lift then.
inline bool rolling(const skater_control::Frame& f) noexcept {
    return f.valid && !f.airborne && !f.rail_family && f.mode<=2 && (f.state==100 || f.state==103 || f.state==605) &&
        (f.contacts==0xc000 || f.contacts==0x4000 || f.contacts==0x8000);
}
// During the lift the wheels are free, and the game may call that its own hop or a flight.
inline bool lifted(const skater_control::Frame& f) noexcept {
    return f.valid && !f.rail_family && f.mode<=2 &&
        (f.state==100 || f.state==103 || f.state==605 || f.state==200 || f.state==201);
}
// What the game shows while it makes the next move is already the next step's: at a kerb first the
// crouch mode goes, then the state, then a wheel, each a step before it is published. Taking that for
// a changed rider lost every step that counts at 7 m/s (build 952: 0 of 2 lifted, 4 steps in each). So the
// rider has to be the published one, and only what he does now has to be something a lift may follow.
inline bool follows(const skater_control::Sample& live) noexcept {
    return live.valid && live.crouch_mode<=2 &&
        (live.state==100 || live.state==103 || live.state==605 || live.state==200 || live.state==201);
}
struct State {
    control_program::StepUp request{};
    bool active{};
    std::uint64_t started{},step{};
    std::uint64_t owner_generation{};
    float ground{};    // The height of the board's root before the lift.
    float asked{};     // The upward speed of the last write.
    Vector speed{};    // The level speed it keeps.
    const char* why{"not reached yet"}; // Why the last step asked for got no lift, or what ended it.
    void drop() noexcept {const auto last=why;*this={};why=last;}
};
struct Plan {
    Vector velocity{};
    bool last{};       // The lift ends with this write.
};
// The velocity for the coming step, or nothing. `held`: a button that means something else here,
// a grind for one, is down. `crouched`: a jump is held.
inline std::optional<Plan> plan(State& s,const control_program::PhysicsStep& row,bool held,bool crouched,std::uint64_t now) noexcept {
    const auto& f=row.frame;const auto& m=row.motion;
    const auto stop=[&](const char* why) noexcept -> std::optional<Plan> {s.why=why;s.drop();return std::nullopt;};
    const auto wait=[&](const char* why) noexcept -> std::optional<Plan> {s.why=why;return std::nullopt;};
    if(!m.known || !m.root_known || !finite(m.velocity) || !finite(m.board_position) || !finite(m.root_position) ||
       !(row.seconds>=.005f && row.seconds<=.04f))
        return s.active && now-s.started>longest_lift_ms?stop("the lift took too long"):wait("the board's motion is unread");
    const auto& r=s.request;
    const auto gap=[&](const Vector& p) noexcept {return (p[0]-r.point[0])*r.out[0]+(p[2]-r.point[2])*r.out[2];};
    const auto toward=[&](const Vector& v) noexcept {return -(v[0]*r.out[0]+v[2]*r.out[2]);};
    const float away=gap(m.board_position);
    // How far the board reaches towards the face, on the way it goes.
    const auto reach=[&](const Vector& v,float end,float beside) noexcept {
        const float whole=level(v);
        const float straight=whole>.1f?std::clamp(toward(v)/whole,0.f,1.f):1.f;
        return end*straight+beside*std::sqrt(1-straight*straight);
    };
    if(!s.active) {
        if(!r.valid_until)return std::nullopt;
        if(now>=r.valid_until)return stop("its time is over");
        if(away<=0)return stop("he is past it");
        if(held)return wait("a button or another move has the board");
        if(!rolling(f))return wait("he is not rolling");
        if(m.board_up[1]<.5f)return wait("the board is not level");
        if(std::abs(m.velocity[1])>1.f)return wait("the board moves up or down");
        const float pace=toward(m.velocity);
        const float whole=level(m.velocity);
        if(whole<slowest || pace<nearing || pace<shallow*whole)return wait("too slow or too shallow");
        // Beside a kerb a held jump is most likely meant for a grind on it, and a slide costs no speed.
        if(crouched && pace<glancing*whole)return wait("he crouches beside it");
        // Whole steps that end before the nose is there, or at least the wheels.
        int steps=static_cast<int>(std::floor((away-reach(m.velocity,front,side+spare))/(pace*row.seconds)));
        if(steps>soft)return wait(too_far);
        if(steps<1 && away-reach(m.velocity,wheels,side)>=pace*row.seconds)steps=1;
        if(steps<1)return wait("the step is too close");
        // A high step, or a late start: no more than a hop, should the next write be refused.
        if((r.rise+clear)/(static_cast<float>(steps)*row.seconds)>fastest)return wait("too high for the time left");
        s.active=true;s.started=now;s.step=f.physics_step;s.owner_generation=f.owner_generation;
        s.ground=m.root_position[1];s.asked=0;s.speed={m.velocity[0],0,m.velocity[2]};
    } else {
        if(f.owner_generation!=s.owner_generation)return stop("another rider");
        if(!lifted(f))return stop("the game took the board");
        if(now<s.started || now-s.started>longest_lift_ms)return stop("the lift took too long");
        if(f.physics_step<s.step || f.physics_step-s.step>4)return stop("steps were missed");
        if(m.velocity[1]>s.asked+popped)return stop("he jumped");
        if(f.physics_step==s.step)return std::nullopt;
        // He may steer or push on the way. What the kerb took is given back, and no more.
        const float had=level(s.speed),has=level(m.velocity);
        const float same=has>.1f?(s.speed[0]*m.velocity[0]+s.speed[2]*m.velocity[2])/(had*has):0;
        if(has>=.985f*had && same>.9f)s.speed={m.velocity[0],0,m.velocity[2]};
        s.step=f.physics_step;
    }
    const float pace=toward(s.speed);
    const bool past=away<-reach(s.speed,wheels,side)-.02f;
    float up=0;
    if(!past && !held && pace>=.5f*nearing) {
        const float left=s.ground+r.rise+clear-m.root_position[1];
        const auto steps=std::clamp(static_cast<int>(std::floor((away-reach(s.speed,front,side+spare))/(pace*row.seconds))),1,soft);
        up=std::clamp(left/(static_cast<float>(steps)*row.seconds),-1.f,fastest);
    }
    Plan out{{s.speed[0],up,s.speed[2]},past || held || pace<.5f*nearing};
    s.asked=up;
    return out;
}
inline std::string line(const control_program::StepStory& s) {
    auto text=std::format("ARCADE STEP UP {} rise={:.3f} end=\"{}\" writes={} steps={} others={} after={} ms",
        s.writes?"over":"none",s.rise,s.why,s.writes,s.asked,s.others,s.after);
    for(std::size_t i=0;i<s.reasons.size() && s.reasons[i];++i)text+=std::format(", {} x{}",s.reasons[i],s.times[i]);
    return text;
}
// Every body moves by the same change, so the board stays level and the rider stays on it.
template<std::size_t N>
bool stage(const control_program::AirMotionExecution& e,const Vector& position,std::array<Vector,N>& velocities,
        std::size_t count) noexcept {
    if(!count || count>N || !lifted(e.frame) || e.source.step!=e.frame.physics_step)return false;
    const auto live=velocities[0];const auto& wanted=e.request.velocity;
    if(!finite(live) || !finite(wanted) || !finite(position) || wanted[1]>fastest || wanted[1]<-1.f ||
       level(wanted)>40.f)return false;
    for(unsigned k=0;k<3;++k)if(!(std::abs(position[k]-e.source.position[k])<.25f))return false;
    auto next=velocities;
    for(std::size_t i=0;i<count;++i) {
        for(unsigned k=0;k<3;++k)next[i][k]+=wanted[k]-live[k];
        if(!finite(next[i]))return false;
    }
    velocities=next;
    return true;
}
}
