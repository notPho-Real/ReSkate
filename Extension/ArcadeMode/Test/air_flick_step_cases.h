#pragma once
// A flip pressed in the air, on the times the Deck logged (AC358, AC365, AC366, AC375, AC379): the game's steps
// in ms after X, and whether the flip came out. In the lost ones the first step came so late that the pulled
// back stick was already gone right after it. In the others it was still there. So it has to outlast a step,
// and the flick must not come later than it did in the flips that worked.
#include "Extension/ArcadeMode/arcade_authored_playback.h"
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace air_flick_step_cases {
struct Press {const char* log;bool flipped;std::vector<int> steps;};
inline const std::vector<Press>& presses() {
    static const std::vector<Press> all{
        {"AC358 X424",false,{33,86,149,182}},{"AC365 X308",false,{52,92,132,171}},
        {"AC365 X464",false,{2,46,88,129,161}},{"AC366 X254",false,{46,71,102,130,159}},
        {"AC375 X227",false,{0,40,76,105,136,160}},{"AC375 X251",false,{2,40,70,104,136}},
        {"AC379 X243",false,{29,76,113,156,189}},
        {"AC353 X101",true,{9,44,77,112,144}},{"AC358 X160",true,{3,32,67,96,126,160}},
        {"AC365 X43",true,{9,43,77,110,145}},{"AC365 X127",true,{0,24,54,88,120,156}},
        {"AC365 X448",true,{10,48,85,123,157}},{"AC366 X35",true,{16,67,98,128,158}},
        {"AC375 X235",true,{8,35,62,83,116,153}},{"AC375 X243",true,{1,25,58,90,124,156}},
        {"AC375 X259",true,{16,55,92,130,162}}};
    return all;
}
struct Told {int kept{-1},flicked{-1};}; // How long the setup outlasts the first step after the press, and when the flick is out.
// The pad is read every 4 ms. `begun` is the read that took the press.
inline Told play(const std::vector<int>& steps,int begun) {
    using namespace dingosdk::arcade_mode;
    constexpr std::array<AuthoredStickStep,4> ground{{{0,-3000,-32767},{18,1500,0},{19,6000,32767},{22,0,0}}};
    const auto path=compile_airborne_flick(ground,false);
    AuthoredPlayback playback;Told told;
    std::uint64_t tick=100;std::size_t next=0;
    while(next<steps.size() && steps[next]<=begun){tick+=2;++next;}
    if(!playback.start(path,tick,false,false,true))throw std::runtime_error("the air flick did not start");
    auto out=playback.sample(tick,1000+begun);int first=-1;
    for(int at=begun+4;at<240;at+=4) {
        while(next<steps.size() && steps[next]<=at){if(first<0)first=steps[next];tick+=2;++next;}
        out=playback.sample(tick,1000+at);
        if(first>=0 && out.owns_stick && out.y==ground[0].y)told.kept=at-first;
        if(told.flicked<0 && out.owns_stick && out.y==ground[2].y)told.flicked=at;
    }
    return told;
}
inline void run() {
    int failed=0;
    for(const auto& press:presses())for(int begun:{2,4,6}) {
        const auto told=play(press.steps,begun);
        // The flick goes out at the second step, or at the first one after the 35 ms of setup.
        int step=0,latest=-1;
        for(int at:press.steps)if(at>begun && ++step>=2 && at>begun+38){latest=at+4;break;}
        if(told.kept<16 || told.flicked<0 || told.flicked>latest) {
            ++failed;
            std::cerr<<"FAILED air flick "<<press.log<<(press.flipped?" (flipped in the game)":" (lost in the game)")<<" begun="<<begun
                <<": setup kept "<<told.kept<<" ms past a step, flick at "<<told.flicked<<" of "<<latest<<'\n';
        }
    }
    if(failed)throw std::runtime_error("an air flip takes its setup back before the game has read it");
}
}
