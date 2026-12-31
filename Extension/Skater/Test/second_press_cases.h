#pragma once
// A rule for the second of two quick presses, in the simulated game of
// lost_press_world.h.
#include "lost_press_cases.h"
namespace second_press_cases {
using namespace survey;
struct Result {
    unsigned grabs=0;
    std::string last;
};
inline Result play(const std::vector<Hold>& held,const Timing& time,unsigned limit,bool with_rule=true) {
    World w;
    w.time=time;
    w.adjust=[&](cp::Definition& d) {
        d.double_press_ms=limit;
        if(!with_rule)return;
        auto again=*std::find_if(d.rules.begin(),d.rules.end(),[](const cp::Rule& r) {
            return r.action==cp::Action::grab && r.pattern.required_tags==1;
        });
        again.grab="airwalk";
        again.pressed_again=true;
        again.pattern.priority=2;
        d.rules.push_back(again);
    };
    w.pad=[&](unsigned at) {return pads(held,at);};
    w.run(60);
    return {static_cast<unsigned>(w.catches.size()),w.grabbed.empty()?std::string{}:w.grabbed.back()};
}
template<class Check> void presses(Check&& say) {
    unsigned doubles=0,runs=0;
    for(const auto& time:timings())for(unsigned gap=90;gap<=240;gap+=30) {
        const auto twice=play({{200,320,A},{640,690,B},{640+gap,900+gap,B}},time,300);
        ++runs;
        doubles+=twice.last=="airwalk";
    }
    if(doubles!=runs)std::cerr<<"second press "<<doubles<<" of "<<runs<<'\n';
    say(doubles==runs,"the second quick press gives its own grab");
    for(const auto& time:timings()) {
        say(play({{200,320,A},{640,900,B}},time,300).last=="basic_bs_grab","one press keeps the ordinary grab");
        say(play({{200,320,A},{600,650,B},{1000,1100,B}},time,300).last=="basic_bs_grab","a late second press is a first press");
        say(play({{200,320,A},{640,690,X},{780,1000,B}},time,300).last=="basic_bs_grab","another button before it does not count");
        say(play({{200,320,A},{640,690,B},{780,1000,B}},time,0,false).last=="basic_bs_grab","without the setting nothing changes");
    }
}
template<class Check> void refusals(Check&& say) {
    const auto base=[]() {
        auto d=arcade();
        d.double_press_ms=300;
        for(auto& r:d.rules)if(r.action==cp::Action::grab && r.pattern.required_tags==1)r.pressed_again=true;
        return d;
    };
    cp::cancel_all();
    say(cp::configure("second",base(),5000).empty(),"a second press rule is accepted");
    auto none=base();none.double_press_ms=0;
    say(!cp::configure("second",none,5000).empty(),"it needs a time");
    auto longer=base();longer.double_press_ms=1001;
    say(!cp::configure("second",longer,5000).empty(),"the time is bounded");
    auto ground=base();
    for(auto& r:ground.rules)if(r.action==cp::Action::grab)r.pressed_again=true;
    say(!cp::configure("second",ground,5000).empty(),"only in the air");
    cp::cancel_all();
}
template<class Check> void run(Check&& say) {
    fixture::reset_frame();
    catalog();
    presses(say);
    refusals(say);
}
}
