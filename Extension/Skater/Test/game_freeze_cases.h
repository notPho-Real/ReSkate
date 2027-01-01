#pragma once
#include "lost_press_cases.h"
// The game stands still for a moment and goes on. AC352 on the Deck: 0.26 s
// without a physics step in a Manual, after which the controls were off and the
// combo was gone. A ride with a freeze in it has to be the ride without one:
// each of these is run both ways and has to end up with the same moves.
namespace survey {
struct FrozenRide {
    const char* name;
    std::vector<Hold> pad;
    std::vector<Phase> script;
    unsigned total;
};
inline std::vector<FrozenRide> frozen_rides() {
    std::vector<Phase> rail(90,Phase{});
    for(unsigned k=20;k<45;++k)rail[k]={401,1,0};
    std::vector<Phase> foot(70,Phase{});
    for(unsigned k=12;k<30;++k)foot[k]={504,0,0};
    return {
        {"riding",{},{},45},
        {"an Ollie",{{200,420,A}},{},60},
        {"a flip",{{200,420,A},{760,840,X}},{},60},
        {"a held grab",{{200,420,A},{720,1150,B}},{},60},
        {"a flip and a grab",{{200,420,A},{720,820,X},{1080,1300,B}},{},60},
        {"a Manual",{{300,370,0,29200},{370,440,0,-29200}},{},60},
        {"a Manual and out of it",{{300,370,0,29200},{370,440,0,-29200},{1100,1300,A}},{},85},
        {"a landing into a Manual",{{200,420,A},{900,970,0,29200},{970,1040,0,-29200}},{},75},
        {"a grind and out of it",{{300,900,Y},{1100,1300,A}},rail,85},
        {"a walk",{},foot,60},
    };
}
struct RideResult {
    std::size_t jumps=0,flips=0,manuals=0;
    std::vector<std::string> grabs;
    bool held=false,kept=false;
    unsigned permitted=0;
    bool operator==(const RideResult&) const=default;
};
inline RideResult result_of(const World& w) {
    RideResult r{w.jumps.size(),w.flips.size(),w.manuals,w.grabbed,w.held_manual(),w.sessions==1 && w.stopped.empty()};
    for(const int decision:w.intent)r.permitted+=decision==3?1u:0u;
    return r;
}
inline void ride_frozen(const FrozenRide& ride,const Timing& ti,unsigned step,unsigned ms,World::Thaw thaw,bool waits,RideResult& out) {
    World w;
    w.time=ti;
    w.script=ride.script;
    if(ms)w.freezes={step};
    w.freeze_ms=ms;
    w.thaw=thaw;
    w.pad_waits=true;
    w.waits=waits;
    w.pad=[&](unsigned n) {
        return pads(ride.pad,n);
    };
    w.run(ride.total+ms/World::period+1);
    out=result_of(w);
}
inline void game_freeze_rides() {
    unsigned old_stops=0,old_runs=0;
    for(const auto& ride:frozen_rides())for(const auto thaw:{World::Thaw::reads,World::Thaw::step,World::Thaw::never_deaf}) {
        Tally kept{std::string("controls stay on through a freeze in ")+ride.name},same{std::string("same moves with a freeze in ")+ride.name+(thaw==World::Thaw::reads?", reads first":thaw==World::Thaw::step?", step first":", reads all along")};
        for(const auto& ti:timings()) {
            RideResult without;
            ride_frozen(ride,ti,0,0,thaw,true,without);
            for(unsigned step=3;step+12<ride.total;++step)for(const unsigned ms:{120u,200u,260u,500u,900u}) {
                RideResult with;
                ride_frozen(ride,ti,step,ms,thaw,true,with);
                // Permission for a rail is counted by the step, not compared exactly.
                const bool rail=with.permitted+3>=without.permitted;
                with.permitted=without.permitted;
                const auto where=tag(ti,step)+"+"+std::to_string(ms);
                kept.add(0,with.kept?1u:0u,where);
                same.add(0,with==without && rail?1u:0u,where);
            }
            // Without the clock that waits, this is the fault itself.
            for(unsigned step=5;step+12<ride.total;step+=7) {
                RideResult old;
                ride_frozen(ride,ti,step,260,World::Thaw::never_deaf,false,old);
                ++old_runs;
                if(!old.kept)++old_stops;
            }
        }
    }
    check(old_runs && old_stops==old_runs,"on the system's own clock every freeze of 260 ms turns the controls off");
}
// A game that is silent for longer is not coming back to the same moment.
inline void game_freeze_ends() {
    Tally t{"controls stop when the game stays silent"};
    for(const auto& ti:timings())for(const unsigned ms:{1200u,2500u}) {
        World w;
        w.time=ti;
        w.freezes={20};
        w.freeze_ms=ms;
        w.thaw=World::Thaw::never_deaf;
        w.pad=[](unsigned) {
            return input::PadOutput{};
        };
        w.run(40+ms/World::period);
        t.add(0,w.stopped.empty()?0u:1u,tag(ti,ms));
    }
}
inline void play_clock_contract() {
    PlayClock clock;
    check(clock.at(5)==5 && clock.at(9000)==9000,"without a step it is the system's clock");
    clock.step(10000);
    check(clock.at(10000)==10000 && clock.at(10000+PlayClock::grace)==10000+PlayClock::grace,"between ordinary steps too");
    std::uint64_t before=0;
    for(std::uint64_t n=10000;n<=10000+PlayClock::longest;++n) {
        check(clock.at(n)>=before && clock.at(n)<=n,"never back, never ahead");
        before=clock.at(n);
    }
    check(before-10000<100,"a second of silence is less than any limit");
    check(clock.at(10001+PlayClock::longest)==10001+PlayClock::longest,"a longer one is real");
    // Freezes add up, and steps at the usual 30 or 60 a second cost nothing.
    std::uint64_t real=10000,seen=before=10000;
    for(unsigned n=1;n<4000;++n) {
        const std::uint64_t gap=(n%97==0)?400:((n%2)?47:16);
        const auto waited=clock.at(real+gap);
        clock.step(real+=gap);
        check(clock.at(real)==waited,"a step moves nothing by itself");
        seen+=gap==400?PlayClock::grace+(400-PlayClock::grace)/PlayClock::slower:gap;
        check(clock.at(real)==seen,"only the silence is taken out");
        check(clock.at(real-1)==seen,"a reading from just before the step is the step's");
    }
    clock.step(real-5);
    check(clock.at(real)==seen,"a step that comes late changes nothing");
    const auto lag=real-seen;
    clock.step(real+=30000);
    check(clock.at(real)==real-lag,"a pause is not taken out");
}
inline void game_freeze_cases() {
    play_clock_contract();
    game_freeze_rides();
    game_freeze_ends();
}
}
