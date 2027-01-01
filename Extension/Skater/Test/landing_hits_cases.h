#pragma once
#include "Extension/Skater/landing_hits.h"
// The log of what the body and the board hit around a guided landing.
template<class Check> void landing_hits_cases(Check check) {
    namespace h=dingosdk::landing_hits;
    namespace b=dingosdk::skater_body;
    const auto has=[](const std::string& line,const char* part){return line.find(part)!=std::string::npos;};
    h::Watch watch;
    h::Step s;s.seconds=1.f/30;s.state=201;s.contacts_known=s.board_known=s.pelvis_known=s.solid_known=true;
    s.board={7.6f,-17.4f,.2f};
    auto line=watch.step(14,s,1000);
    check(has(line,"sequence=14 t=air step=33.3ms state=201 board=unknown>7.60/-17.40/0.20"),"the last step in the air is told, with no speed before it");
    check(has(line,"solid=no parts=none") && has(line,"asked=0/0 reasons=none causes=0"),"a clean step says so");
    // AC431, sequence 14: touchdown, the knock 0.1 s later and the request with it.
    s.state=100;s.board={16.5f,-1.6f,.1f};
    line=watch.step(14,s,1033);
    check(has(line,"t=0 ") && has(line,"board=7.60/-17.40/0.20>16.50/-1.60/0.10"),"time counts from touchdown, the speed before is the last step's");
    s.board={9.6f,3.2f,.1f};s.solid=true;s.groups[6]=4.2f;
    auto& shin=s.body.bodies[b::index(b::Bone::right_leg)];
    shin.touching=true;shin.impact=4.2f;shin.hit.world=true;shin.normal=dingosdk::game::Vec3{0,1,0};shin.point=dingosdk::game::Vec3{-79.4f,5.8f,-2.1f};
    auto& foot=s.body.bodies[b::index(b::Bone::left_foot)];
    foot.touching=true;foot.impact=1;foot.hit.board=foot.hit.world=true;
    watch.asked(14,0x04808000,0x80000500,0);
    watch.reason(14,13,4.25f);
    line=watch.step(14,s,1133);
    check(has(line,"t=100 ") && has(line,">9.60/3.20/0.10") && has(line,"solid=yes"),"the knock shows in one line");
    check(has(line,"Right shin>world:4.20 n=0.00/1.00/0.00 at=-79.40/5.80/-2.10"),"with the part, what it hit, the surface and the place");
    check(has(line,"Left foot>world+board:1.00"),"one part can hit two things");
    check(has(line,"groups=0.00/0.00/0.00/0.00/0.00/0.00/4.20/0.00"),"the game's groups");
    check(has(line,"asked=8000/100 reasons=13:4.25 causes=0"),"only the fall's own request bits, and the game's reason");
    line=watch.step(14,s,1166);
    check(has(line,"asked=0/0 reasons=none"),"a request belongs to its own step");
    check(has(line,"board=9.60/3.20/0.10>9.60/3.20/0.10"),"and so does the speed before");
    check(watch.wants(14,1033+h::window_ms) && !watch.wants(14,1033+h::window_ms+1) && watch.wants(15,1033+h::window_ms+1),
        "nothing is read once a landing is told, and the next one is");
    check(watch.step(14,s,1033+h::window_ms+1).empty(),"nothing after the window");
    watch.asked(15,0x8000,0,0);
    line=watch.step(15,s,9000);
    check(has(line,"sequence=15 t=0 ") && has(line,"board=unknown>") && has(line,"asked=8000/0"),"the next landing starts over and keeps a request that came first");
    unsigned lines=0;
    s.state=201;
    for(unsigned i=0;i<500;++i)lines+=!watch.step(16,s,10000+i).empty();
    check(lines==h::longest_lines,"one landing cannot fill the log");
    s={};s.state=100;
    line=watch.step(17,s,20000);
    check(has(line,"board=unknown>unknown pelvis=unknown solid=unknown parts=unknown"),"what could not be read is unknown, not nothing");
}
