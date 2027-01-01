#pragma once
#include "native_grab_stale_cases.h"
#include <string_view>
// Grabs in one run on flat ground, with no reset between them (AC345, build
// 929): three Airwalks, and only the first one counted. The stand-in adds what
// that log shows and the older one left out. A foot takes about half a second
// to come back to the board, with the grab still on, and a wrong grab stays on
// for about 0.3 s after the hand opens. A landing inside that time keeps the
// family, however early the button went up: in 17 of 17 flights on 928 and 929
// the grab was still on in the last reading before the landing exactly when
// the next one started with a family left over.
namespace grab_run_cases {
namespace catalog=dingosdk::skater_actions::grabs;
struct Game {
    stale_grab_cases::Game now;
    bool foot{},wrong{};double open_since{-1};
    void step(double at,bool air,const catalog::Control& pad) {
        if(!air) {now.step(at,false,pad);foot=wrong=false;open_since=-1;return;}
        if(pad.feet && now.grabbing)foot=true;
        if(now.grabbing && !pad.hands) {
            if(open_since<0)open_since=at;
            if(at-open_since<(foot?500:wrong?300:0)) {now.left=now.right=false;now.selector=pad.y!=0;return;}
        }
        const bool started=!now.grabbing;const int left_over=now.family;
        now.step(at,air,pad);
        if(now.grabbing && started){wrong=left_over!=0;foot=false;}
        if(!now.grabbing)foot=wrong=false;
        if(pad.hands)open_since=-1;
    }
    catalog::RetargetObservation read() const {return now.read();}
};
struct Grab {std::string_view name;int at,held,land;};
template<class Lease>
std::string fly(Game& game,const Grab& g,bool keep=false) {
    constexpr double step=1000./30,poll=8,late=10;
    Lease lease;catalog::Control pad{};std::vector<std::pair<double,catalog::Control>> sent;
    double next=step,feet=-1;bool asked{};std::string counted;const std::uint64_t base=10000;
    for(double now=0;now<g.land;now+=poll) {
        while(next<=now) {
            for(const auto& [at,c]:sent)if(at+late<=next)pad=c;
            // The DLL looks once before each of the game's own steps.
            if constexpr(requires{lease.left_over(game.read(),false);})
                if(asked && !keep && lease.left_over(game.read(),false))game.now.family=0;
            game.step(next,true,pad);
            if(game.now.grabbing && pad.feet){if(feet<0)feet=next;}else feet=-1;
            next+=step;
        }
        if(now<g.at)continue;
        const auto clock=base+std::uint64_t(now);const bool held=now<g.at+g.held;
        if(!asked){lease.request(catalog::find(g.name),clock,held);asked=true;}
        lease.refresh(clock,held,true);
        sent.push_back({now,lease.intent(clock)?lease.controls(game.read(),true):catalog::Control{}});
        const auto* s=lease.selected();
        if(!s || !game.now.grabbing || game.now.family!=s->family)continue;
        // The log has 0.23 s from the grab to its pose, with a foot or without.
        if(now-game.now.since>=230 && (!s->one_footer || feet>=0) &&
           lease.acknowledge(s->one_footer?0:s->detail,1,0,1,true,true,true,s->one_footer))counted=s->name;
    }
    game.step(next,false,{});
    return counted;
}
template<class Lease> void run() {
    // The Deck's own run: 0.83 s of air, B after 40 ms and for 188 ms.
    const Grab airwalk{"airwalk",40,188,830};
    {
        Game game;
        check(fly<Lease>(game,airwalk,true)=="airwalk" && game.now.family==6,"the first Airwalk counts and leaves its family, as on the Deck");
        check(fly<Lease>(game,airwalk,true).empty(),"the stand-in repeats the second Airwalk that gave nothing");
        check(fly<Lease>(game,airwalk,true).empty(),"and the third");
    }
    {
        Game game;
        for(int i=0;i<6;++i)check(fly<Lease>(game,airwalk)=="airwalk","every Airwalk of a run counts");
    }
    // Any grab after any other, on a small jump and a large one.
    for(const auto& first:catalog::profiles)for(const auto& second:catalog::profiles)for(int land:{830,1500}) {
        if(first.hands==3u || second.hands==3u)continue;
        Game game;fly<Lease>(game,{first.name,40,188,land});
        Game clean;const auto alone=fly<Lease>(clean,{second.name,40,188,land});
        const auto why=std::string(second.name)+" after "+std::string(first.name)+" is the same as on its own";
        check(fly<Lease>(game,{second.name,40,188,land})==alone,why.c_str());
    }
}
// What may be cleared, and above all what may not.
template<class Lease> void limits() {
    using Seen=catalog::RetargetObservation;
    Lease none;const Seen rest{true,false,false,false,false,6,false};
    check(!none.left_over(rest,false),"without a press of ours nothing is touched");
    Lease lease;lease.request(catalog::find("airwalk"),1000,true);
    check(lease.left_over(rest,false),"a family with no grab behind it is a leftover");
    check(!lease.left_over(rest,true),"a foot still off the board is not");
    check(!lease.left_over({false,false,false,false,false,6,false},false),"nor is one that could not be read");
    check(!lease.left_over({true,false,false,false,false,0,false},false),"nothing to do without one");
    check(!lease.left_over({true,true,false,false,false,6,false},false),"a grab on its way out ends by itself");
    check(!lease.left_over({true,false,true,false,true,6,true},false),"a grab on its way in keeps its family");
    check(!lease.left_over({true,false,false,true,false,6,false},false),"a left hand already out keeps it");
    check(!lease.left_over({true,false,false,false,true,6,false},false),"and a right one");
    lease.controls({true,true,true,false,true,6,true},true);
    check(lease.acknowledge(0,1,0,1,true,true,true,12) && !lease.left_over(rest,false),"a grab that counted is never touched");
    Lease next;next.request(catalog::find("tailgrab"),1000,true);next.request(catalog::find("nosegrab"),1100,true);
    check(!next.left_over(rest,false),"nor the change from one grab to another");
}
}
