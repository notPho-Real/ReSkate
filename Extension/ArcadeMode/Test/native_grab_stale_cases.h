#pragma once
#include <cmath>
#include <string>
#include <utility>
#include <vector>
// A stand-in for the game's grab states, checked against 21 double and single
// taps on the Deck (AC342) and 12 held grabs (AC340). One rule makes the wrong
// grabs: a grab must spend one step in the air without a hand to give up its
// family. One let go too close to the landing keeps it, and the next grab then
// ignores the selector and comes out as a plain one.
// Uses the including file's own check function.
namespace stale_grab_cases {
namespace catalog=dingosdk::skater_actions::grabs;
struct Game {
    int family{};bool grabbing{},left{},right{},selector{};
    double since{};
    void step(double now,bool air,const catalog::Control& pad) {
        if(!air) {grabbing=left=right=false;selector=false;return;} // The family stays.
        if(!pad.hands) {if(grabbing)family=0;grabbing=left=right=false;}
        else {
            const bool l=(pad.hands&1u)!=0,r=(pad.hands&2u)!=0;
            if(!grabbing) {
                const bool plain=family!=0 || !selector;
                family=plain?(l && r?9:l?1:2):pad.y<0?(l && r?10:6):3;
                since=now;
            }
            grabbing=true;left=l;right=r;
        }
        selector=pad.y!=0;
    }
    catalog::RetargetObservation read() const {return {true,grabbing,grabbing,left,right,family,selector};}
};
struct Press {int at,held;const char* grab;};
struct Try {const char* what;std::vector<Press> presses;int land;bool deck_right;};
struct Result {std::string counted;bool wrong{};};
// Down + B, Up + B and Down-left + B, once or twice, in the Deck's own order.
inline std::vector<Try> deck_tries() {
    const char *t="tailgrab",*f="one_foot_tailgrab",*n="nosegrab",*r="rocket_air";
    return {
        {"1",{{0,68,t}},1526,true},{"2",{{0,68,t}},1520,true},
        {"3",{{0,68,t},{168,280,f}},1418,true},{"4",{{0,68,t},{168,280,f}},1425,true},
        {"5",{{0,64,n},{164,280,r}},1732,true},{"6",{{0,68,n},{172,276,r}},1528,true},
        {"7",{{0,152,t},{252,280,f}},1454,false},{"8",{{0,152,t},{252,280,f}},1558,false},
        {"9",{{0,149,n},{248,281,r}},1597,true},{"10",{{0,152,n},{252,280,r}},1018,false},
        {"11",{{0,248,t},{292,276,f}},1534,false},{"12",{{0,252,t},{292,280,f}},1567,false},
        {"13",{{0,248,n},{288,280,r}},1498,true},{"14",{{0,248,n},{288,280,r}},1424,false},
        {"15",{{0,68,t}},1536,false},{"16",{{0,68,t}},1520,false},
        {"17",{{0,69,t},{169,280,f}},1561,false},{"18",{{0,68,t},{168,280,f}},1392,true},
        {"19",{{0,68,n},{168,280,r}},1587,true},{"20",{{0,68,n},{168,280,r}},1570,false},
        {"21",{{0,152,t},{252,280,f}},1493,true},
    };
}
inline std::vector<Try> held_tries() {
    const char *t="tailgrab",*n="nosegrab",*b="benihana";
    return {{"h1",{{0,448,t}},1413,true},{"h2",{{0,448,t}},1525,true},{"h3",{{0,452,n}},1656,true},
        {"h4",{{0,449,n}},922,true},{"h5",{{0,448,b}},1454,true},{"h6",{{0,452,b}},1500,true},
        {"h7",{{0,452,t}},1391,true},{"h8",{{0,452,t}},1428,true},{"h9",{{0,452,n}},1661,true},
        {"h10",{{0,452,n}},1388,true},{"h11",{{0,452,b}},1521,true},{"h12",{{0,453,b}},1489,true}};
}
// One jump with the shipped lease. The game steps every 33.3 ms and lands on a
// step. The pad reaches it a few milliseconds after a poll.
template<class Lease>
Result jump(Game& game,const Try& t,double shift=0) {
    constexpr double step=1000./30,poll=8,late=10;
    Lease lease;Result out;catalog::Control pad{};std::vector<std::pair<double,catalog::Control>> sent;
    double next=t.land-std::floor(t.land/step)*step+shift;std::size_t press=0,asked=0;
    bool started{};double feet=-1;
    const std::uint64_t base=10000;
    while(next>step)next-=step;
    for(double now=0;now<t.land+shift;now+=poll) {
        while(next<=now) {
            for(const auto& [at,c]:sent)if(at+late<=next)pad=c;
            const bool was=game.grabbing;
            game.step(next,next<t.land+shift-1,pad);
            if(!was && game.grabbing)started=true;
            if(game.grabbing && pad.feet){if(feet<0)feet=next;}else feet=-1;
            next+=step;
        }
        const auto clock=base+std::uint64_t(now);
        // A press waits a quarter of a second for the grab in the way.
        while(press<t.presses.size() && now>=t.presses[press].at) {
            const auto& p=t.presses[press];const auto seen=game.read();
            const auto* profile=catalog::find(p.grab);const bool held=now<p.at+p.held;
            bool wrong{};
            if constexpr(requires{lease.corrects(seen,clock);})wrong=lease.corrects(seen,clock);
            if(!press || !started || wrong || seen.eligible(lease.selected())) {
                lease.request(profile,clock,held);
                if constexpr(requires{lease.correct(seen);})if(wrong)lease.correct(seen);
                started=false;asked=++press;
            } else if(now>p.at+250)++press;
            else break;
        }
        if(!asked)continue;
        const auto& p=t.presses[asked-1];
        lease.refresh(clock,now>=p.at && now<p.at+p.held,true);
        const auto c=lease.intent(clock)?lease.controls(game.read(),true):catalog::Control{};
        sent.push_back({now,c});if(sent.size()>8)sent.erase(sent.begin());
        const auto* s=lease.selected();
        if(!s || !game.grabbing)continue;
        // The loop, or a foot off the board, shows about 200 ms after the hand.
        const bool loop=now-game.since>=230,foot=feet>=0 && now-feet>=60;
        if(game.family==s->family && (s->one_footer?foot:loop) &&
            lease.acknowledge(s->one_footer?0:s->detail,1,0,1,true,true,true,s->one_footer))
            out.counted=s->name;
        if(loop && !out.wrong && game.family!=s->family && (game.family==1 || game.family==2))out.wrong=true;
    }
    game.step(next,false,{});
    return out;
}
// Every order and every step offset: what the player asked for last comes out.
template<class Lease>
void deck_order() {
    for(double shift=0;shift<33;shift+=4) {
        Game game;
        for(const auto& tries:{deck_tries(),held_tries()})for(const auto& t:tries) {
            const auto r=jump<Lease>(game,t,shift);
            const auto why=std::string("try ")+t.what+" gives the grab asked for last, got "+(r.counted.empty()?"nothing":r.counted);
            check(r.counted==t.presses.back().grab,why.c_str());
        }
    }
}
// Whatever the last flight left behind.
template<class Lease>
void leftovers() {
    for(int family:{0,1,2,3,6,9,10})for(double shift=0;shift<33;shift+=4)
        for(const char* name:{"tailgrab","nosegrab","rocket_air","benihana","one_foot_tailgrab","melon","basic_bs_grab"})
            for(int held:{68,150,250,450,1200}) {
                const auto* p=catalog::find(name);if(!p)continue;
                Game game;game.family=family;
                const auto r=jump<Lease>(game,{"left over",{{0,held,name}},1400,true},shift);
                const auto why=std::string(name)+" after family "+std::to_string(family)+" held "+std::to_string(held);
                check(r.counted==name,why.c_str());
                if(held<1000)check(!game.family,(why+" leaves nothing behind").c_str());
            }
}
template<class Lease> void run() {deck_order<Lease>();leftovers<Lease>();}
}
