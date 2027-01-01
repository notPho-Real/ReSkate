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
template<class Check> void air_fall_cases(Check check) {
    namespace h=dingosdk::landing_hits;
    namespace b=dingosdk::skater_body;
    const auto has=[](const std::string& line,const char* part){return line.find(part)!=std::string::npos;};
    // AC433, 11:15:41: a roof drop, a Madonna just begun, wiped out 16 m above the ramp.
    h::AirFall air;
    h::Step fly;fly.seconds=1.f/30;fly.state=201;fly.contacts_known=fly.board_known=fly.pelvis_known=fly.solid_known=true;
    unsigned quiet=0;
    for(int i=0;i<60;++i){fly.board={.6f,-.27f*static_cast<float>(i),0};air.asked(344,0x0d004000,0x400,0);quiet+=static_cast<unsigned>(air.step(344,fly,1000+33*i).size());}
    check(quiet==0,"a flight that stays up writes nothing");
    auto& knee=fly.body.bodies[b::index(b::Bone::right_leg)];
    knee.touching=true;knee.impact=6.5f;knee.hit.board=true;
    fly.board={.6f,-11.5f,0};
    air.reason(344,13,6.5f);
    air.asked(344,0x0b608000,0x500,0x2000);
    auto told=air.step(344,fly,3000);
    check(told.size()==h::AirFall::steps_before+1,"the fall brings the steps before it and its own");
    check(has(told.front(),"sequence=344 t=-119 ") && has(told.front(),"parts=none") && has(told.front(),"asked=0/0"),"oldest first, timed from the fall");
    check(has(told.back(),"t=+0 ") && has(told.back(),"state=201") && has(told.back(),"board=0.60/-15.93/0.00>0.60/-11.50/0.00"),"the speed shows the knock");
    check(has(told.back(),"Right shin>board:6.50") && has(told.back(),"asked=8000/100 reasons=13:6.50 causes=2000"),"what hit what, and the game's reason");
    fly.state=504;
    unsigned after=0;
    for(int i=1;i<20;++i)after+=static_cast<unsigned>(air.step(344,fly,3000+33*i).size());
    check(after==h::AirFall::steps_after,"a few steps after it, once");
    // AC431: the fall can come as the state alone.
    fly.state=201;(void)air.step(52,fly,9000);
    fly.state=300;
    told=air.step(52,fly,9033);
    check(told.size()==2 && has(told[0],"sequence=52 t=-33 ") && has(told[1],"state=300"),"a wipeout without a request is told too, and only from its own flight");
    // A landing is the other log's.
    fly.state=201;(void)air.step(53,fly,9100);
    fly.state=100;air.asked(53,0x8000,0x100,0);
    check(air.step(53,fly,9133).empty(),"a fall asked for on the ground is not a fall in the air");
    fly.state=504;
    check(air.step(53,fly,9166).empty(),"nor is the wipeout that follows it");
    h::Flight flight;
    check(!flight.open(1) && !flight.covers(7,1),"no flight at first");
    flight.steered(7,344,1000);
    check(flight.open(1001) && flight.covers(7,1000+h::Flight::gap_ms-1)==344,"a steered flight counts a little longer");
    check(!flight.covers(7,1000+h::Flight::gap_ms) && !flight.covers(8,1001) && !flight.covers(0,1001),"then ends, and is one skater's");
    flight.steered(0,345,1100);flight.steered(7,0,1100);
    check(flight.covers(7,1101)==344,"without a skater or a number nothing changes");
}
