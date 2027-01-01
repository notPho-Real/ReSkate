#pragma once
#include "move_request_cases.h"
// A flip or grab pressed after A is let go in a Manual belongs to that jump.
// AC352 on the Deck: X 20 and 100 ms after A went up, both with the board still
// on the ground (it left 240 ms after A), gave a plain Ollie 15 times of 15.
// Single taps worked there, but those recorded came in the air, 292 ms or more after A.
namespace survey {
struct Exit {
    World world;
    unsigned claims{}; // Presses a plugin got for a move of the Manual.
};
inline Exit leave_manual(Timing time,std::vector<Hold> held,bool claiming=false) {
    Exit r;
    auto& w=r.world;
    w.time=time;
    w.tune=[](cp::Definition& d) {double_tap_rules(d);};
    w.pad=[&held](unsigned at) {return pads(held,at);};
    // As the flatland pairs do it: each press read, then asked for by its number.
    if(claiming)w.polled=[&r](unsigned now) {
        for(const unsigned control:{13u,14u}) {
            const auto seen=cp::press("survey",control,0,false,now);
            if(!seen || !seen->sequence || seen->claimed || !seen->balance_episode || seen->at!=now)continue;
            const auto got=cp::press("survey",control,seen->sequence,true,now);
            r.claims+=got && got->claimed;
        }
    };
    w.run(95);
    return r;
}
// A Manual from the ground, then A for 200 ms. It goes up at 1400.
inline std::vector<Hold> manual_then_jump(std::vector<Hold> more) {
    more.insert(more.end(),{{400,460,0,29200},{460,520,0,-29200},{1200,1400,A}});
    return more;
}
inline bool was_balanced(const World& w) {
    const auto at=w.balanced.find(35);
    return at!=w.balanced.end() && at->second;
}
// The board leaves the ground 220 to 320 ms after A.
inline void manual_exit_flips() {
    Tally one{"one flip press out of a Manual"},two{"two flip presses out of a Manual"},three{"three flip presses out of a Manual"},
        across{"flip presses on both sides of the takeoff out of a Manual"};
    for(auto ti:timings())for(unsigned at=8;at<300;at+=12)for(unsigned count=1;count<=3;++count) {
        if(!polled(ti,1400+at,1440+at))continue;
        std::vector<Hold> taps;
        for(unsigned n=0;n<count;++n)taps.push_back({1400+at+n*80,1440+at+n*80,X});
        const auto r=leave_manual(ti,manual_then_jump(taps));
        const auto& w=r.world;
        check(was_balanced(w) && w.jumps.size()==1,"the Manual is held and A jumps out of it");
        const unsigned last=1400+at+(count-1)*80;
        const auto first=w.started.empty()?0:w.started.front();
        if(count==1)one.add(at,first==4 && w.started.size()==1,tag(ti,at));
        else if(last+ti.poll<w.took_off)(count==2?two:three).add(at,first==10 && w.started.size()==1,tag(ti,at));
        else across.add(at,w.started.empty()?0u:1u,tag(ti,at));
    }
}
inline void manual_exit_grabs() {
    Tally t{"grab pressed out of a Manual"},both{"grab behind a flip out of a Manual"};
    for(auto ti:timings())for(unsigned at=8;at<300;at+=12) {
        if(!polled(ti,1400+at,1440+at))continue;
        t.add(at,leave_manual(ti,manual_then_jump({{1400+at,1700+at,B}})).world.catches.size(),tag(ti,at));
        const auto r=leave_manual(ti,manual_then_jump({{1400+at,1440+at,X},{1480+at,1900+at,B}}));
        both.add(at,r.world.flips.size()+r.world.catches.size()>0,tag(ti,at));
    }
}
// The Manual's own moves keep their presses, and a held A keeps its say.
inline void manual_exit_refusals() {
    for(auto ti:timings())for(unsigned at=0;at<60;at+=12)for(const unsigned button:{X,B}) {
        const auto under=leave_manual(ti,manual_then_jump({{1230+at,1270+at,button},{1310+at,1350+at,button}})).world;
        check(under.jumps.size()==1 && under.flips.empty() && under.catches.empty(),"a press while A is down in a Manual stays ignored");
        const auto before=leave_manual(ti,manual_then_jump({{960+at,1000+at,button},{1040+at,1080+at,button}}),true);
        check(before.world.jumps.size()==1 && before.world.flips.empty() && before.world.catches.empty(),"presses before A are no tricks of the jump");
        const auto flat=leave_manual(ti,{{400,460,0,29200},{460,520,0,-29200},{1000+at,1040+at,button},{1080+at,1120+at,button}},true);
        check(was_balanced(flat.world) && flat.world.jumps.empty() && flat.world.flips.empty() && flat.world.catches.empty(),
            "presses in a Manual without A do not flip or grab");
        if(polled(ti,1000+at,1040+at) && polled(ti,1080+at,1120+at))
            check(flat.claims==2 && before.claims==2,"and the Manual's own moves can still have them");
        const auto after=leave_manual(ti,manual_then_jump({{1410+at,1450+at,button},{1490+at,1530+at,button}}),true);
        check(!after.claims,"but not the ones made for the jump");
        if(polled(ti,1410+at,1450+at))check(after.world.flips.size()+after.world.catches.size()>0,"which still come out");
    }
}
// The same three presses in an ordinary Ollie.
inline void three_taps_riding() {
    Tally t{"three flip presses before an ordinary takeoff"};
    for(auto ti:timings())for(unsigned x=325;x<400;x+=7) {
        const auto w=tapped(ti,{{x,x+32,X},{x+64,x+96,X},{x+128,x+160,X}});
        if(!polled(ti,x,x+32) || !polled(ti,x+64,x+96) || !polled(ti,x+128,x+160) || x+128+ti.poll>=w.took_off)continue;
        t.add(x,w.started==std::vector<int>{10},tag(ti,x));
    }
}
inline void manual_exit_cases() {
    catalog();
    double_tap_catalog();
    manual_exit_flips();
    manual_exit_grabs();
    manual_exit_refusals();
    three_taps_riding();
}
}
