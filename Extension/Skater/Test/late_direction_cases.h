#pragma once
// A direction that comes just after X or B still picks the trick, in the
// simulated game of lost_press_world.h. AC455 on the Deck: X, then Right 0.05 s
// later, gave a Kickflip, and B, then Down, a plain grab.
#include "lost_press_cases.h"
namespace late_direction_cases {
using namespace survey;
struct Result {
    std::vector<int> started;
    std::vector<std::string> grabbed;
    unsigned at{}; // When the trick was asked for.
};
// down is when the stick goes down and up again, 0 for never.
inline Result play(const Timing& time,std::vector<Hold> held,unsigned from,unsigned to,unsigned wait_ms) {
    World w;
    w.time=time;
    w.tune=[&](cp::Definition& d) {
        d.press_wait->direction_ms=wait_ms;
        std::vector<cp::Rule> more;
        for(const auto& r:d.rules) {
            if(r.pattern.count!=1 || (r.action!=cp::Action::kickflip && r.action!=cp::Action::grab))continue;
            auto other=r;
            other.direction=std::int16_t{2};
            if(r.action==cp::Action::grab)other.grab="airwalk";else {other.action=cp::Action::pop_shove_it;other.repeat_limit=1;other.repeat_ms=0;other.cancel_controls=0;}
            more.push_back(other);
        }
        d.rules.insert(d.rules.end(),more.begin(),more.end());
    };
    if(from)held.push_back({from,to,0,-29200});
    w.pad=[&](unsigned at) {return pads(held,at);};
    w.run(60);
    Result r{w.started,w.grabbed,0};
    if(!w.flips.empty())r.at=w.flips.front();
    else if(!w.catches.empty())r.at=w.catches.front();
    return r;
}
template<class Check> void run(Check&& say) {
    fixture::reset_frame();
    catalog();
    constexpr unsigned wait=80;
    constexpr int kick=2,shove=4;
    unsigned flips=0,grabs=0,runs=0,first=0;
    for(const auto& time:timings())for(unsigned at=430;at<=760;at+=30)for(const unsigned late:{20u,35u,50u}) {
        const std::vector<Hold> x{{200,320,A},{at,at+80,X}},b{{200,320,A},{at,at+300,B}};
        if(!polled(time,at,at+late))continue; // Both came in one read: that always worked.
        ++runs;
        const auto flip=play(time,x,at+late,at+160,wait);
        const auto grab=play(time,b,at+late,at+300,wait);
        flips+=flip.started==std::vector<int>{shove};
        grabs+=grab.grabbed==std::vector<std::string>{"airwalk"};
        first+=play(time,x,at+late,at+160,0).started==std::vector<int>{shove};
    }
    std::cout<<"late direction: flips "<<flips<<" and grabs "<<grabs<<" of "<<runs<<", without the wait "<<first<<'\n';
    say(flips==runs,"a direction just after X picks the flip");
    say(grabs==runs,"a direction just after B picks the grab");
    for(const auto& time:timings())for(unsigned at=430;at<=760;at+=66) {
        const std::vector<Hold> x{{200,320,A},{at,at+80,X}},b{{200,320,A},{at,at+300,B}};
        const auto plain=play(time,x,0,0,wait),quick=play(time,x,0,0,0);
        say(plain.started==std::vector<int>{kick},"a plain X stays a Kickflip");
        say(plain.at<=quick.at+wait+time.poll+1,"and waits no longer than it has to");
        say(play(time,b,0,0,wait).grabbed==std::vector<std::string>{"basic_bs_grab"},"a plain B stays the plain grab");
        const auto held=play(time,x,at-60,at+160,wait),held0=play(time,x,at-60,at+160,0);
        say(held.started==std::vector<int>{shove} && held.at==held0.at,"a direction held before X needs no wait");
        say(play(time,x,at+200,at+300,wait).started==std::vector<int>{kick},"a direction long after X is for something else");
        // A short tap of the button and of the direction.
        if(polled(time,at,at+40) && polled(time,at+40,at+75))
            say(play(time,{{200,320,A},{at,at+40,X}},at+40,at+75,wait).started==std::vector<int>{shove},"two short taps, one after the other");
    }
}
}
