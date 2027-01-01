#pragma once
#include "lost_press_cases.h"
// The board can spring off the ground again in its first steps after a landing.
// AC347 on the Deck: six second Manuals in a line, each landed on both trucks and
// then touched nothing for a step or hopped for three. The game went on into the
// Manual, but it was never counted, and the next A did nothing.
namespace survey {
inline std::vector<std::pair<std::string,std::vector<Phase>>> bounces() {
    const Phase both{100,1,0xc000},none{100,1,0},rear{100,1,0x4000},front{100,1,0x8000};
    const Phase hop{200,1,0},hop_down{200,1,0xc000};
    return {
        {"level",{both}},
        {"level, nothing, rear, level",{both,none,rear,both}},
        {"level, nothing, level",{both,none,both}},
        {"level, nothing twice, rear, level",{both,none,none,rear,both}},
        {"level, hop, level",{both,hop,hop,hop_down,both,both}},
        {"level, hop, nothing, front, level",{both,hop,hop,none,front,both}},
        {"front, nothing, level",{front,none,both}},
        {"front, hop, level",{front,hop,hop,both}},
        {"level twice, nothing, rear, level",{both,both,none,rear,both}},
        {"level, nothing, level, nothing, level",{both,none,both,none,both}},
    };
}
// The recorded line: a Manual, an Ollie, a Manual in the air, and A 323 ms after
// the landing, held for 200 ms.
inline void bounced_manual_row(const std::string& name,const std::vector<Phase>& landing) {
    Tally kept{"second Manual after landing "+name},jumps{"A in the second Manual after landing "+name};
    for(auto ti:timings())for(unsigned at=0;at<200;at+=9) {
        World w;
        w.time=ti;
        w.flight=20;
        unsigned next=~0u/2;
        w.pad=[&](unsigned n) {
            if(w.jumps.size()==1)w.landing=landing;
            if(w.jumps.size()==2 && next==~0u/2)next=(w.jumps[1]/33+5+20)*33+323;
            return pads({{200,320,A},{620,680,0,29200},{680,740,0,-29200},{1900+at,2000+at,A},{2350+at,2420+at,0,29200},{2460+at,2530+at,0,-29200},{next,next+200,A}},n);
        };
        w.run(140);
        if(w.jumps.size()<2)continue;
        const unsigned land=w.jumps[1]/33+5+20;
        kept.add(at/60*60,w.balanced[land+8]?1u:0u,tag(ti,at));
        jumps.add(at/60*60,w.jumps.size()==3 && w.jumps[2]>next+200 && w.jumps[2]<=next+440?1u:0u,tag(ti,at));
    }
}
// A flight is no bounce. What was asked for in the one before it is over.
inline void long_bounce_row() {
    Tally t{"no Manual from before a flight of its own"};
    for(auto ti:timings())for(unsigned at=0;at<200;at+=18) {
        World w;
        w.time=ti;
        w.flight=20;
        w.pad=[&](unsigned n) {
            if(w.jumps.size()==1 && w.landing.size()==1) {
                w.landing.insert(w.landing.end(),14,{200,1,0});
                w.landing.push_back({100,1,0xc000});
            }
            return pads({{200,320,A},{620,680,0,29200},{680,740,0,-29200},{1900+at,2000+at,A},{2350+at,2420+at,0,29200},{2460+at,2530+at,0,-29200}},n);
        };
        w.run(130);
        if(w.jumps.size()<2)continue;
        const unsigned land=w.jumps[1]/33+5+20+15;
        t.add(at/60*60,!w.balanced[land+8]?1u:0u,tag(ti,at));
    }
}
// A bounce without a Manual asked for makes none, and a fall in one ends it.
inline void bounce_keeps_rules() {
    const Phase both{100,1,0xc000},none{100,1,0},rear{100,1,0x4000},hop{200,1,0};
    Tally plain{"no Manual from a bounced landing without one"},bail{"a fall from a bounce ends the Manual"},board{"stepping off in a bounce ends the Manual"},
        late{"Manual flicked just before a bounced landing"},turned{"Manual flicked before a turning landing that bounces"};
    for(auto ti:timings())for(unsigned at=0;at<200;at+=9)for(int kind:{0,1,2,3,4}) {
        World w;
        w.time=ti;
        w.flight=20;
        w.landing={both,none,rear,both};
        if(kind==1)w.landing={both,none,{300,0,0},{300,0,0}};
        if(kind==2)w.landing={both,hop,{504,0,0},{504,0,0}};
        if(kind==4)w.landing={{101,1,0xc000},{101,1,0xc000},both,none,rear,both};
        if(kind==1 || kind==2)w.landing.insert(w.landing.end(),40,w.landing.back());
        w.pad=[&](unsigned n) {
            const unsigned flick=kind==3?(w.jumps.empty()?~0u/2:(w.jumps[0]/33+25)*33-160-at/2):700+at;
            if(!kind)return pads({{200,320,A}},n);
            return pads({{200,320,A},{flick,flick+60,0,29200},{flick+60,flick+120,0,-29200}},n);
        };
        w.run(90);
        if(w.jumps.size()!=1)continue;
        const unsigned land=w.jumps[0]/33+25;
        const bool held=w.balanced[land+9] && w.balanced[land+14];
        (kind==0?plain:kind==1?bail:kind==2?board:kind==3?late:turned).add(at/60*60,(held==(kind>2)) && (kind>2 || !w.held_manual())?1u:0u,tag(ti,at));
    }
}
inline void bounced_landing_cases() {
    catalog();
    for(const auto& [name,landing]:bounces())bounced_manual_row(name,landing);
    long_bounce_row();
    bounce_keeps_rules();
}
}
