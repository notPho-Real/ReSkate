#pragma once
#include "Extension/Skater/landing_watch.h"
// The log of what the game asks for around a guided landing: every change once, with its place in the step.
template<class Check> void landing_watch_cases(Check check) {
    namespace w=dingosdk::landing_watch;
    const auto has=[](const std::string& line,const char* part){return line.find(part)!=std::string::npos;};
    w::Watch watch;
    w::Look look;look.state=100;look.requests={0x02800000,0,0,0,0x400,0};
    auto line=watch.look(306,"choose",look,1000);
    check(has(line,"sequence=306 t=0 at=choose state=100 requests=02800000,00000000"),"the first look shows everything");
    check(watch.look(306,"chosen",look,1001).empty(),"no change, no line");
    // AC365 F306, 71 ms after touchdown.
    look.requests[0]|=0x8000;look.requests[4]|=0x80000100;look.causes=1ull<<13;look.told[7]=1;
    line=watch.look(306,"choose",look,1071);
    check(has(line,"t=71 at=choose") && has(line,"changed=8000,0,0,0,80000100,0"),"the request is named with its time and place");
    check(has(line,"causes=2000") && has(line,"told=87:0>1"),"and what was recorded and told with it");
    for(unsigned i=0;i<500;++i){look.flags=i+1;(void)watch.look(306,"publish",look,1100+i);}
    look.flags=7777;
    check(watch.look(306,"publish",look,2000).empty(),"one landing cannot fill the log");
    check(has(watch.look(307,"choose",look,3000),"sequence=307 t=0"),"the next landing has its own lines and time");
    check(watch.look(0,"choose",look,3001).empty() && watch.look(9223372038093093887ull,"choose",look,3002).empty(),
        "no landing and wall touches are left out");
}
