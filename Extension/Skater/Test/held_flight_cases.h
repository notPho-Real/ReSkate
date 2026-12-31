#pragma once
#include "Extension/Skater/held_flight.h"
// Times from AC326: the flight plan and the bail of two riders held above a post.
namespace held_flight_cases {
using namespace dingosdk;
// The game's side of it: when the plan has been over for `patience`, it bails.
struct Game {
    float elapsed{},duration{};
    float over{};
    bool bailed(float patience,float seconds) noexcept {
        elapsed+=seconds;
        over=elapsed>duration?over+seconds:0;
        return over>=patience;
    }
};
inline float bail_after(float plan,float patience,bool held,unsigned hz) {
    Game game{0,plan,0};
    const float seconds=1.f/static_cast<float>(hz);
    for(unsigned step=0;step<20*hz;++step) {
        float next{};
        // Caught .2 s after takeoff.
        if(held && game.elapsed>.2f && held_flight::keep_open(game.elapsed,game.duration,next))game.duration=next;
        if(game.bailed(patience,seconds))return game.elapsed;
    }
    return 0;
}
inline void plan() {
    for(const unsigned hz:{30u,60u,120u}) {
        const float first=bail_after(.92f,.47f,false,hz),second=bail_after(.94f,.50f,false,hz);
        check(std::abs(first-1.40f)<.08f && std::abs(second-1.44f)<.08f,"without the hold's plan the recorded bails come back");
        check(bail_after(.92f,.47f,true,hz)==0 && bail_after(.94f,.50f,true,hz)==0,"a held rider's flight never runs out");
    }
    float next=0;
    check(held_flight::keep_open(1.f,.92f,next) && std::abs(next-1.9f)<.001f,"a plan that ran out is opened again");
    check(held_flight::keep_open(.5f,.92f,next) && std::abs(next-1.4f)<.001f,"and one about to");
    next=7;
    check(!held_flight::keep_open(.1f,3.f,next) && next==7,"a longer plan is left alone");
    for(const float bad:{-1.f,1e9f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}) {
        check(!held_flight::keep_open(bad,1.f,next) && next==7,"an unknown clock is not written over");
        check(!held_flight::keep_open(1.f,bad,next) && next==7,"nor an unknown plan");
    }
}
inline void step_off() {
    held_flight::StepOff guard;
    check(!guard.refuses(5,1000),"nobody is held");
    guard.hold(5,1000);
    check(guard.refuses(5,1000) && guard.refuses(5,1199),"a held rider is not put on foot");
    check(!guard.refuses(5,1200),"it ends when the hold's steps stop");
    check(!guard.refuses(6,1100) && !guard.refuses(0,1100),"only that rider");
    guard.hold(0,1100);
    check(!guard.refuses(0,1100) && guard.refuses(5,1100),"no rider is no hold");
    guard.hold(6,1150);
    check(guard.refuses(6,1160) && !guard.refuses(5,1160),"a new rider takes it over");
}
inline void run() {plan();step_off();}
}
