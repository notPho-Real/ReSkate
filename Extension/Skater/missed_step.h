#pragma once
#include "Extension/Skater/landing_pitch.h"
#include <array>
#include <cmath>
#include <cstdint>
// A guided flight publishes two targets on every physics step: the rider's
// reference, and then the board's drive target that follows from it. When the
// first is missed, the game drives the board to its own path instead, which can
// be 1.7 m away. AC439, sequence 122: the board moved 1.3 m in one step, through
// the rider, and the game wiped him out 0.09 s later, 17 m over the ramp.
namespace dingosdk::missed_step {
inline constexpr unsigned longest=3; // Steps in a row that may go on without a reference of their own.
struct Driven {
    std::uint64_t sequence{},step{};
    landing_pitch::Matrix target{},actual{};
    landing_pitch::Vec velocity{};
};
// The board goes on as it was driven last: the same turn, and the same place
// before the board itself. `supplied` is the game's target, which it replaces.
// A flip turns the board by the game's own target, so only the place is ours.
template<class Validate>
bool coast(const Driven& last,std::uint64_t sequence,std::uint64_t step,const landing_pitch::Matrix& actual,
        const landing_pitch::Vec& velocity,float seconds,const landing_pitch::Matrix& supplied,bool flipping,
        Validate valid,landing_pitch::Matrix& out) noexcept {
    if(!sequence || last.sequence!=sequence || step<=last.step || step-last.step>longest ||
       !(seconds>0 && seconds<.2f))return false;
    auto result=supplied;
    float reach=0,moved=0;
    for(unsigned k=0;k<3;++k) {
        const float ahead=last.target[12+k]-last.actual[12+k],travel=actual[12+k]-last.actual[12+k];
        result[12+k]=actual[12+k]+ahead+(velocity[k]-last.velocity[k])*seconds;
        reach+=ahead*ahead;moved+=travel*travel;
        if(!flipping)for(unsigned row=0;row<3;++row)result[row*4+k]=last.target[row*4+k];
    }
    // Something else moved the board, or the last target was not near it.
    if(!(reach<2.5f*2.5f) || !(moved<6.f*6.f) || !valid(result))return false;
    out=result;
    return true;
}
}
