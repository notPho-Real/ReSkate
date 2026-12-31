#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
// A rider who is held in the air (a plugin's freeze) has no landing to come to.
// The game does not know that. At takeoff it plans how long the flight lasts, and
// some time after that plan has run out its animation gives up: it asks for a
// wipeout and for a step off the board. AC326 held two riders still above a post.
// The plan ran out .92 and .94 s after takeoff, and both bailed .47 and .50 later.
namespace dingosdk::held_flight {
// What is left of the plan while the hold lasts, in seconds. A rider who is let
// go with a jump has about this long until the wheels are down.
inline constexpr float left=.9f;
inline bool keep_open(float elapsed,float duration,float& next) noexcept {
    if(!(elapsed>=0 && elapsed<600) || !(duration>=0 && duration<600) || duration>=elapsed+left)return false;
    next=elapsed+left;
    return true;
}
// The game's state choice reads the step off before the wipeout, so refusing the
// wipeout alone still puts a held rider on foot. Named by the hold's own physics
// steps, and it ends by itself when those stop.
class StepOff {
public:
    static constexpr std::uint64_t gap_ms=200;
    void hold(std::uintptr_t core,std::uint64_t now) noexcept {
        if(!core)return;
        core_.store(0,std::memory_order_release);
        until_.store(now+gap_ms,std::memory_order_relaxed);
        core_.store(core,std::memory_order_release);
    }
    bool refuses(std::uintptr_t core,std::uint64_t now) const noexcept {
        return core && core_.load(std::memory_order_acquire)==core && now<until_.load(std::memory_order_relaxed);
    }
private:
    std::atomic<std::uintptr_t> core_{};
    std::atomic<std::uint64_t> until_{};
};
inline StepOff& step_off() noexcept {static StepOff value;return value;}
// The game flies the board along the path that its takeoff planned, and that path
// runs on while the rider is held. In AC330 the board was 3 to 4 m further on in the
// first step after the hold, at 12 and 80 m/s, and one of two riders fell. So the
// path is planned again from where the rider is whenever it has left them, or when
// the plugin flies them another way. A jump off a hold then is the game's own path.
class Follow {
public:
    using Vec=std::array<float,3>;
    static constexpr float gravity=9.81f;
    static constexpr float place=.15f;  // metres the path may be from the rider
    static constexpr float speed=1.5f;  // and m/s from the way they are flown
    bool due(std::uintptr_t core,const Vec& at,const Vec& flown,std::uint64_t now) const noexcept {
        const auto finite=[](const Vec& p){return std::all_of(p.begin(),p.end(),[](float f){return std::isfinite(f);});};
        if(!core || !finite(at) || !finite(flown))return false;
        if(core!=core_ || now<at_ || now-at_>StepOff::gap_ms*5)return true;
        const float t=static_cast<float>(now-at_)*.001f;
        const float dx=from_[0]+speed_[0]*t-at[0],dy=from_[1]+speed_[1]*t-.5f*gravity*t*t-at[1],
            dz=from_[2]+speed_[2]*t-at[2];
        const float vx=speed_[0]-flown[0],vy=speed_[1]-gravity*t-flown[1],vz=speed_[2]-flown[2];
        return dx*dx+dy*dy+dz*dz>place*place || vx*vx+vy*vy+vz*vz>speed*speed;
    }
    // The game took a path from here.
    void took(std::uintptr_t core,const Vec& at,const Vec& flown,std::uint64_t now) noexcept {
        core_=core;from_=at;speed_=flown;at_=now;
    }
private:
    std::uintptr_t core_{};
    Vec from_{},speed_{};
    std::uint64_t at_{};
};
// The game drives a point near the rider's hips, and both the board and every new path
// start from it. Left alone it sinks away from a held rider: in AC331 the board dropped
// .60 to .75 m to it in the first step after the hold. While the hold lasts it is kept
// over the board as it was when the hold began. Used on the physics thread only.
class Anchor {
public:
    using Vec=std::array<float,3>;
    static constexpr float reach=1.5f;
    // Every step of the hold, after the game drove its point there at that speed. The
    // board has not moved in this step yet, so the point is compared a step earlier.
    void hold(std::uintptr_t rig,const Vec& driven,const Vec& speed,const Vec& board,float seconds,std::uint64_t now) noexcept {
        const bool fresh=rig!=rig_ || now<at_ || now-at_>=StepOff::gap_ms;
        rig_=rig;at_=now;
        if(!fresh)return;
        float square{};
        for(std::size_t i=0;i<3;++i) {
            over_[i]=driven[i]-speed[i]*seconds-board[i];
            square+=over_[i]*over_[i];
        }
        known_=rig && std::isfinite(square) && square<reach*reach;
    }
    bool point(std::uintptr_t rig,const Vec& board,const Vec& flown,float seconds,std::uint64_t now,Vec& out) const noexcept {
        if(!known_ || !rig || rig!=rig_ || now<at_ || now-at_>=StepOff::gap_ms)return false;
        Vec next{};
        for(std::size_t i=0;i<3;++i) {
            next[i]=board[i]+over_[i]+flown[i]*seconds;
            if(!std::isfinite(next[i]))return false;
        }
        out=next;
        return true;
    }
    void end() noexcept {rig_=0;known_=false;}
private:
    std::uintptr_t rig_{};
    Vec over_{};
    std::uint64_t at_{};
    bool known_{};
};
}
