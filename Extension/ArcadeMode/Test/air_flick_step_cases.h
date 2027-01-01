#pragma once
// A flip pressed in the air, on the times the Deck logged: the game's steps in ms after X, when the flick
// could begin (a press made while a wall holds the rider waits for its end), and whether the flip came out.
// The game reads the stick once a step, just before or just after that step is seen here. In 96 presses
// beside a wall (AC358 to AC392) the flip came out whenever the full flick was read within 87 ms of the
// start, and was lost in all five where that read came 100 ms or later. The flick went out on the very step
// it was meant for, so a game that read first got it one step late, and with steps of 40 ms that was too late.
// So the setup has to be there for the first step, and the full flick before the second.
#include "Extension/ArcadeMode/arcade_authored_playback.h"
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace air_flick_step_cases {
struct Press {const char* log;bool flipped;int begun;std::vector<int> steps;};
inline const std::vector<Press>& presses() {
    static const std::vector<Press> all{
        {"AC395 X151",false,32,{22,71,110,151,186,214}},
        {"AC392 X833",false,30,{21,70,112,150,185,213}},{"AC365 X464",false,4,{2,46,88,129,161}},
        {"AC375 X227",false,4,{0,40,76,105,136,160}},{"AC375 X251",false,4,{2,40,70,104,136}},
        {"AC379 X243",false,39,{29,76,113,156,189}},
        {"AC358 X424",false,4,{33,86,149,182}},{"AC366 X254",false,4,{46,71,102,130,159}},
        {"AC392 X199",true,83,{74,119,154,192,230}},{"AC387 X437",true,41,{33,81,118,155,193}},
        {"AC387 X501",true,71,{55,115,146,180,212}},{"AC392 X151",true,44,{36,72,102,130,161}},
        {"AC392 X841",true,4,{19,46,67,100,131}},{"AC392 X167",true,4,{19,46,74,92,124}},
        {"AC353 X101",true,4,{9,44,77,112,144}},{"AC358 X160",true,4,{3,32,67,96,126,160}},
        {"AC365 X127",true,4,{0,24,54,88,120,156}},{"AC365 X448",true,4,{10,48,85,123,157}},
        {"AC366 X35",true,4,{16,67,98,128,158}},{"AC375 X235",true,4,{8,35,62,83,116,153}},
        {"AC375 X259",true,4,{16,55,92,130,162}}};
    return all;
}
enum class Read {none,setup,middle,flick};
// What the game reads at each of its steps after the start. `late` is how long after the step it reads;
// below zero it has not met what this step sends. The pad is read every 4 ms.
inline std::vector<Read> reads(const Press& press,int phase,int late) {
    using namespace dingosdk::arcade_mode;
    constexpr std::array<AuthoredStickStep,4> ground{{{0,-3000,-32767},{18,1500,0},{19,6000,32767},{22,0,0}}};
    const auto path=compile_airborne_flick(ground,false);
    AuthoredPlayback playback;
    const int begun=press.begun+phase;
    std::uint64_t tick=100;std::size_t next=0;
    while(next<press.steps.size() && press.steps[next]<=begun){tick+=2;++next;}
    std::size_t due=next;
    if(!playback.start(path,tick,false,false,true))throw std::runtime_error("the air flick did not start");
    std::vector<Read> all;Read shown=Read::none;
    for(int at=begun;due<press.steps.size();at+=4) {
        while(due<press.steps.size() && press.steps[due]+late<at){all.push_back(shown);++due;}
        while(next<press.steps.size() && press.steps[next]<=at){tick+=2;++next;}
        const auto out=playback.sample(tick,1000+at);
        shown=!out.owns_stick?Read::none:out.y==ground[0].y?Read::setup:out.y==ground[2].y?Read::flick:
            (out.x||out.y)?Read::middle:Read::none;
    }
    return all;
}
// X 1 to 6 ms before a step, with steps of about 40 ms: lost in all three logged (AC365, AC375, AC401), while
// every press a little earlier or later came out. That step counted as the one which had read the setup, but
// it can come too soon after the start for that. The setup then ran out by its 35 ms, before the next step.
// So with the first read a little early and the next ones a little late, one still has to find the setup.
inline int just_before_a_step() {
    int failed=0;
    const std::vector<Press> close{
        {"AC401 X775",false,4,{6,43,84,126,166}},{"AC365 X818",false,4,{4,49,90,130,170}},
        {"AC375 X168",false,0,{1,42,78,114,150}}};
    for(const auto& press:close)for(int early:{-4,-3,-2,-1,0})for(int late:{0,2,4}) {
        const auto first_reads=reads(press,0,early),later_reads=reads(press,0,late);
        auto all=later_reads;all.front()=first_reads.front();
        std::size_t first=0;while(first<all.size() && all[first]==Read::none)++first;
        std::size_t flick=first;while(flick<all.size() && all[flick]!=Read::flick)++flick;
        const bool seen=first<all.size() && all[first]==Read::setup;
        if(!seen || flick>first+2 || flick>=all.size()) {
            ++failed;
            std::cerr<<"FAILED air flick "<<press.log<<" just before a step: reads "<<early<<" then "<<late<<" ms after it, setup read "<<seen<<'\n';
        }
    }
    return failed;
}
inline void run() {
    int failed=0;
    for(const auto& press:presses())for(int phase:{0,2})for(int late:{-1,4,10}) {
        const auto all=reads(press,phase,late);
        std::vector<int> after;
        for(int at:press.steps)if(at>press.begun+phase)after.push_back(at);
        // A step right after the start can still be read without the setup, and one of under
        // 28 ms can be over before the flick. The next one then counts, well within the 87 ms.
        std::size_t first=0;while(first<all.size() && all[first]==Read::none)++first;
        std::size_t flick=first;while(flick<all.size() && all[flick]!=Read::flick)++flick;
        const bool seen=first<all.size() && all[first]==Read::setup;
        const int took=flick<all.size()?after[flick]-press.begun-phase:-1;
        const bool second=flick==first+1;
        // In the flips that worked the game had the flick for two steps.
        int held=0;for(auto at=flick;at<all.size() && all[at]==Read::flick;++at)++held;
        const bool cut=held<2 && flick+1<all.size();
        if(!seen || took<0 || (took>87 && !second) || cut) {
            ++failed;
            std::cerr<<"FAILED air flick "<<press.log<<(press.flipped?" (flipped in the game)":" (lost in the game)")
                <<" phase="<<phase<<" read "<<late<<" ms after the step: setup read "<<seen<<", flick read "<<took<<" ms after the start, for "<<held<<" steps\n";
        }
    }
    failed+=just_before_a_step();
    if(failed)throw std::runtime_error("an air flip's flick reaches the game a step late");
}
}
