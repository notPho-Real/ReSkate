#pragma once
// Presses which a player makes and the game never sees. Each row runs one kind
// of press through the simulated game of lost_press_world.h at many times, and
// says how many of them may be lost. A new way to lose a press gets a row here
// first, which has to fail.
#include "lost_press_world.h"
namespace survey {
constexpr unsigned A=0x1000,B=0x2000,X=0x4000,Y=0x8000;
struct Limit {
    const char* row;
    unsigned lost; // In thousandths.
    bool refused; // The rider holds another button, so nearly all have to be lost.
};
// Every other row allows none.
constexpr Limit limits[]{
    // The wheels change on five steps running, and a slow pad read at just the
    // wrong moment reaches the game on none of them. Not seen on the Deck.
    {"second Manual after landing level, nothing, level, nothing",40,false},
    {"A in the second Manual after landing level, nothing, level, nothing",40,false},
    // A held button owns the input, so these are refused on purpose.
    {"flip pressed while A is still down",950,true},
    {"grab pressed while A is still down",950,true},
    {"Manual flicked with X still down, air",1000,true},
    {"Manual flicked with B still down, air",1000,true},
    {"Manual flicked with Y still down, air",1000,true},
    // The second press arrives inside the first grab's own start.
    {"grab then grab, second only",20,false},
    {"grab pressed while the last grab still ends",20,false},
    {"big air, still rising: grab then grab",15,false},
    // The game reads the stick just as a truck lifts or a rail is caught.
    {"one truck lifts for a step while A is held",45,false},
    {"jump pressed as a rail is caught or its trucks change",35,false},
    {"held Y, input stops for 250",60,false},
    // The board is not ridden yet, and the press is older than it may be once it is.
    {"X stamped while getting on (504 to 100)",80,false},
    {"B stamped while getting on (504 to 100)",80,false},
    {"A stamped while getting on (504 to 100)",80,false},
    // Pressed and let go again while the whole game stood still and read nothing.
    {"grab after the game stops for 110",35,false},
    {"grab after the game stops for 150",130,false},
    {"grab after the game stops for 200",160,false},
    // The landing step follows a freeze of most of a second, on the slowest pad.
    {"same moves with a freeze in a Manual and out of it, step first",1,false},
    {"same moves with a freeze in a landing into a Manual, step first",1,false},
    // Let go at the very end of the time in which the game still jumps.
    {"A down 0 ms into a short rail, let go in the 66 ms after it",40,false},
    {"A down 40 ms into a short rail, let go in the 66 ms after it",40,false},
    {"A down 80 ms into a short rail, let go in the 66 ms after it",40,false},
};
struct Tally {
    std::string name;
    std::size_t runs=0,lost=0,twice=0;
    std::string where;
    void add(unsigned,std::size_t got,const std::string& example,std::size_t want=1) {
        ++runs;
        if(got<want) {
            ++lost;
            if(where.size()<160)where+=" "+example;
        }
        if(got>want)++twice;
    }
    explicit Tally(std::string row) : name(std::move(row)) {}
    Tally(const Tally&)=delete;
    Tally& operator=(const Tally&)=delete;
    ~Tally() {
        Limit limit{"",0,false};
        for(const auto& row:limits)if(name.starts_with(row.row))limit=row;
        const auto share=runs?lost*1000/runs:0;
        const bool ok=runs && (limit.refused?share>=limit.lost:share<=limit.lost) && (!twice || name=="flip and grab pressed in one poll");
        if(!ok)std::cerr<<name<<": lost "<<lost<<" of "<<runs<<", twice "<<twice<<" |"<<where<<'\n';
        check(ok,"no press is lost, made up or taken twice beyond its row's limit");
    }
};
struct Hold {
    unsigned from,to;
    unsigned buttons=0;
    int ly=0;
    bool rt=false;
};
inline input::PadOutput pads(const std::vector<Hold>& held,unsigned at) {
    input::PadOutput pad{};
    for(const auto& hold:held)if(at>=hold.from && at<hold.to) {
        pad.buttons=static_cast<std::uint16_t>(pad.buttons|hold.buttons);
        if(hold.ly)pad.left_y=static_cast<std::int16_t>(hold.ly);
        if(hold.rt)pad.right_trigger=255;
    }
    return pad;
}
// How often the pad is read, and how far the live game runs ahead of its last
// published step. The last value is how late in a step the game reads the stick.
inline std::vector<Timing> timings() {
    return {{4,0,0,0,0},{8,3,8,8,8,16,6},{16,0,25,5,15,16,12},{30,3,25,25,25,16,20},{30,0,5,25,12}};
}
inline std::string tag(const Timing& timing,unsigned at) {
    return std::to_string(at)+"@"+std::to_string(timing.poll)+"/"+std::to_string(timing.offset);
}
// Whether the pad is read at all while a button is down.
inline bool polled(Timing ti,unsigned from,unsigned to) {
    unsigned c=0;
    for(unsigned n=1001;n<4000;++n)c+=(n+ti.offset)%ti.poll==0&&n-1000>=from&&n-1000<to;
    return c;
}
// In parts, so that no function needs a large stack.
inline void air_cases() {
    // An Ollie from A 200..320 leaves the ground about 400 to 530 ms.
    {
        Tally t{"base Ollie alone"};
        for(auto ti:timings()) {
            World w;
            w.time=ti;
            w.pad=[](unsigned n) {
                return pads({{200,320,A}},n);
            };
            w.run(50);
            t.add(0,w.jumps.size(),tag(ti,0));
        }
    }
    for(unsigned b:{X,B})for(unsigned hold:{30u,100u}) {
        Tally t{std::string(b==X?"flip":"grab")+" in an Ollie, held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<800;at+=17) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{520+at,520+at+hold,b}},n);
            };
            w.run(56);
            if(w.jumps.empty())continue;
            unsigned up=w.jumps[0]+33*5,down=up+33*22;
            if(520+at<up||520+at+90>down)continue;
            t.add((520+at-up)/100*100,b==X?w.flips.size():w.catches.size(),tag(ti,at));
        }
    }
    for(int k=0;k<4;++k) {
        const unsigned p=k&1?B:X,q=k&2?B:X;
        Tally t{std::string("")+(p==X?"flip":"grab")+" then "+(q==X?"flip":"grab")+", second only"};
        for(auto ti:timings())for(unsigned gap=k==0?330:60;gap<460;gap+=33) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{620,660,p},{620+gap,620+gap+60,q}},n);
            };
            w.run(56);
            t.add(gap/100*100,w.flips.size()+w.catches.size(),tag(ti,gap),2);
        }
    }
    {
        Tally t{"jump with one truck down for 3 steps"};
        for(auto ti:timings())for(unsigned at=0;at<200;at+=11) {
            World w;
            w.time=ti;
            w.script.assign(100,{});
            for(unsigned k=10;k<13;++k)w.script[k].trucks=0x4000;
            w.pad=[&](unsigned n) {
                return pads({{290+at,290+at+130,A}},n);
            };
            w.run(50);
            t.add(at/33*33,w.jumps.size(),tag(ti,at));
        }
    }
    {
        Tally t{"one truck lifts for a step while A is held"};
        for(auto ti:timings())for(unsigned k=8;k<20;++k) {
            World w;
            w.time=ti;
            w.script.assign(100,{});
            w.script[k].trucks=0x4000;
            w.pad=[&](unsigned n) {
                return pads({{200,600,A}},n);
            };
            w.run(50);
            t.add(k,w.jumps.size(),tag(ti,k));
        }
    }
    {
        Tally t{"jump pressed in a turn (101) or crouch (103)"};
        for(auto ti:timings())for(unsigned s:{101u,103u})for(unsigned at=0;at<130;at+=11) {
            World w;
            w.time=ti;
            w.script.assign(100,{});
            for(unsigned k=10;k<14;++k)w.script[k].state=s;
            w.pad=[&](unsigned n) {
                return pads({{330+at,330+at+130,A}},n);
            };
            w.run(50);
            t.add(s,w.jumps.size(),tag(ti,at));
        }
    }
    {
        Tally t{"jump pressed as the board lands from a drop"};
        for(auto ti:timings())for(unsigned at=0;at<260;at+=11) {
            World w;
            w.time=ti;
            w.script.assign(100,{});
            for(unsigned k=2;k<12;++k)w.script[k]={201,2,0};
            w.script[12]={100,2,0x4000};
            w.script[13].trucks=w.script[14].trucks=0x4000;
            w.pad=[&](unsigned n) {
                return pads({{396+at,396+at+130,A}},n);
            };
            w.run(50);
            t.add(at/33*33,w.jumps.size(),tag(ti,at));
        }
    }
    {
        for(unsigned hold:{60u,120u}) {
            Tally t{"Manual flicked in a drop without a jump, held "+std::to_string(hold)};
            for(auto ti:timings())for(unsigned at=0;at<700;at+=13) {
                World w;
                w.time=ti;
                w.script.assign(100,{});
                w.script[8]={200,1,0};
                for(unsigned k=9;k<34;++k)w.script[k]={201,k<11?1u:2u,0};
                w.script[34]={100,2,0x4000};
                w.pad=[&](unsigned n) {
                    return pads({{264+at,264+at+hold,0,29200},{264+at+hold,264+at+hold+80,0,-29200}},n);
                };
                w.run(50);
                t.add(at/100*100,w.manuals,tag(ti,at));
            }
        }
    }
    {
        Tally t{"Manual flicked while rolling, one truck lifts"};
        for(auto ti:timings())for(unsigned at=0;at<200;at+=9) {
            World w;
            w.time=ti;
            w.script.assign(100,{});
            for(unsigned k=10;k<12;++k)w.script[k].trucks=0x4000;
            w.pad=[&](unsigned n) {
                return pads({{264+at,264+at+60,0,29200},{264+at+60,264+at+140,0,-29200}},n);
            };
            w.run(50);
            t.add(at/33*33,w.manuals,tag(ti,at));
        }
    }
    for(unsigned o:{X,B,A}) {
        Tally t{std::string("held Y pressed while ")+(o==X?"X":o==B?"B":"A")+" is still down"};
        for(auto ti:timings())for(unsigned over=0;over<100;over+=20) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,o==A?320u:200u,A},{200,o==A?200u:320u,A},{o==A?200u:620u,o==A?320u:700u,o},{(o==A?320u:700u)-over,1500,Y}},n);
            };
            w.run(44);
            if(w.jumps.empty()) {
                t.add(1000,0,"nojump"+tag(ti,over));
                continue;
            }
            unsigned k=(w.jumps[0]/33)+5+15;
            t.add(over,w.intent.size()>k&&w.intent[k]==3?1u:0u,tag(ti,over));
        }
    }
    {
        for(unsigned ms:{60u,100u,120u,160u,250u}) {
            Tally y{"held Y, input stops for "+std::to_string(ms)},x{"Ollie with A held, input stops for "+std::to_string(ms)};
            for(auto ti:timings())for(unsigned k=5;k<26;k+=2) {
                World w;
                w.time=ti;
                w.stalls={k};
                w.stall_ms=ms;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{420,1600,Y}},n);
                };
                w.run(46);
                if(!w.jumps.empty()) {
                    unsigned at=(w.jumps[0]/33)+5+17;
                    if(k*33>420)y.add(k,w.intent.size()>at&&w.intent[at]==3?1u:0u,tag(ti,k));
                }
                World v;
                v.time=ti;
                v.stalls={k};
                v.stall_ms=ms;
                v.pad=[&](unsigned n) {
                    return pads({{200,900,A}},n);
                };
                v.run(50);
                x.add(k,v.jumps.size(),tag(ti,k)+(v.stopped.empty()?"":"!"+v.stopped));
            }
        }
    }
    {
        for(unsigned hold:{40u,110u}) {
            Tally t{"jump pressed as a rail is caught or its trucks change, held "+std::to_string(hold)};
            for(auto ti:timings())for(unsigned at=0;at<330;at+=7) {
                World w;
                w.time=ti;
                w.script.assign(100,{});
                for(unsigned k=2;k<12;++k)w.script[k]={201,2,0};
                w.script[12]={401,2,0};
                for(unsigned k=13;k<40;++k)w.script[k]={401,1,k%3==0?0x4000u:k%3==1?0xc000u:0x8000u};
                w.pad=[&](unsigned n) {
                    return pads({{396+at,396+at+hold,A}},n);
                };
                w.run(38);
                t.add(at/66*66,w.jumps.size(),tag(ti,at));
            }
        }
    }
    for(unsigned b:{X,B})for(unsigned hold:{20u,40u,90u}) {
        Tally t{std::string("")+(b==X?"flip":"grab")+" within 200 ms of leaving the ground, held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<200;at+=7) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{420+at,420+at+hold,b}},n);
            };
            w.run(56);
            // A tap which no poll saw cannot count.
            bool seen=false;
            for(unsigned n=1001;n<3000;++n)if((n+ti.offset)%ti.poll==0&&n-1000>=420+at&&n-1000<420+at+hold)seen=true;
            if(w.jumps.empty()||!seen||420+at<w.jumps[0])continue;
            t.add((420+at-w.jumps[0])/33*33,b==X?w.flips.size():w.catches.size(),tag(ti,at));
        }
    }
}
inline void early_cases() {
    for(unsigned b:{X,B}) {
        Tally t{std::string("")+(b==X?"flip":"grab")+" pressed while A is still down"};
        for(auto ti:timings())for(unsigned at=210;at<320;at+=20) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{at,at+60,b}},n);
            };
            w.run(50);
            t.add((320-at)/40*40,b==X?w.flips.size():w.catches.size(),tag(ti,at));
        }
    }
    {
        Tally t{"Y pressed during a grab, held after it"};
        for(auto ti:timings())for(unsigned at=0;at<120;at+=20) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{560,760,B},{640+at,1600,Y}},n);
            };
            w.run(44);
            if(w.jumps.empty())continue;
            unsigned k=(w.jumps[0]/33)+5+19;
            t.add(at,w.intent.size()>k&&w.intent[k]==3?1u:0u,tag(ti,at));
        }
    }
    for(unsigned ms:{60u,110u,150u,200u}) {
        Tally a{"Ollie, the whole game stops for "+std::to_string(ms)},x{"grab after the game stops for "+std::to_string(ms)},y{"held Y while the game stops for "+std::to_string(ms)};
        for(auto ti:timings())for(unsigned k=5;k<24;++k) {
            World w;
            w.time=ti;
            w.freezes={k};
            w.freeze_ms=ms;
            w.pad=[&](unsigned n) {
                return pads({{200,900,A}},n);
            };
            w.run(60);
            a.add(k,w.jumps.size(),tag(ti,k)+(w.stopped.empty()?"":"!"));
            World v;
            v.time=ti;
            v.freezes={k};
            v.freeze_ms=ms;
            v.pad=[&](unsigned n) {
                return pads({{200,320,A},{600+ms,700+ms,B}},n);
            };
            v.run(60);
            if(!v.jumps.empty())x.add(k,v.catches.size(),tag(ti,k)+(v.stopped.empty()?"":"!"));
            World z;
            z.time=ti;
            z.freezes={k};
            z.freeze_ms=ms;
            z.pad=[&](unsigned n) {
                return pads({{200,320,A},{420,2600,Y}},n);
            };
            z.run(60);
            if(!z.jumps.empty()&&k>13) {
                unsigned q=0;
                for(unsigned i=0;i<z.intent.size();++i)if(z.intent[i]==3)q=i;
                y.add(k,q>=k+3?1u:0u,tag(ti,k)+(z.stopped.empty()?"":"!"));
            }
        }
    }
    {
        Tally t{"grab pressed while the last grab still ends"};
        for(auto ti:timings())for(unsigned gap=80;gap<300;gap+=20) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{560,620,B},{560+gap,620+gap,B}},n);
            };
            w.run(56);
            t.add(gap/50*50,w.catches.size(),tag(ti,gap),2);
        }
    }
    {
        Tally t{"flip and grab pressed in one poll"};
        for(auto ti:timings())for(unsigned at=0;at<60;at+=9) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{580+at,680+at,X|B}},n);
            };
            w.run(56);
            t.add(0,w.flips.size()+w.catches.size(),tag(ti,at));
        }
    }
    {
        for(unsigned b:{X,B,Y}) {
            Tally t{std::string("Manual flicked with ")+(b==X?"X":b==B?"B":"Y")+" still down, air"};
            for(auto ti:timings())for(unsigned at=0;at<300;at+=30) {
                World w;
                w.time=ti;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{640+at,720+at,0,29200},{720+at,800+at,0,-29200},{600+at,760+at,b}},n);
                };
                w.run(56);
                t.add(at/100*100,w.manuals,tag(ti,at));
            }
        }
    }
    {
        Tally t{"Manual flicked long before landing"};
        for(auto ti:timings())for(unsigned len:{30u,40u,50u,60u,80u,110u}) {
            World w;
            w.time=ti;
            w.script.assign(200,{});
            for(unsigned k=2;k<2+len;++k)w.script[k]={201,2,0};
            w.pad=[&](unsigned n) {
                return pads({{120,180,0,29200},{180,260,0,-29200}},n);
            };
            w.run(len+20);
            const auto s=w.balanced[len+8]?1u:0u;
            t.add(len*33,s,tag(ti,len));
        }
    }
    for(unsigned b:{X,B}) {
        Tally t{std::string("")+(b==X?"flip":"grab")+" pressed between A up and the takeoff"};
        for(auto ti:timings())for(unsigned at=0;at<120;at+=9)for(unsigned hold:{40u,90u}) {
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{321+at,321+at+hold,b}},n);
            };
            w.run(56);
            t.add(at/33*33,b==X?w.flips.size():w.catches.size(),tag(ti,at));
        }
    }
    for(unsigned shape=0;shape<9;++shape) {
        static const std::array<std::vector<Phase>,9> shapes{{{{100,1,0xc000}},{{100,1,0x4000},{100,1,0xc000}},{{100,1,0x8000},{100,1,0xc000}},{{100,2,0x4000},{100,1,0xc000}},{{100,2,0x8000},{100,1,0xc000}},{{101,1,0xc000},{101,1,0xc000},{100,1,0xc000}},{{101,1,0x4000},{101,1,0xc000},{100,1,0xc000}},{{101,1,0xc000},{100,1,0x4000},{100,1,0xc000}},{{101,1,0xc000},{101,1,0xc000},{101,1,0xc000},{101,1,0xc000},{100,1,0xc000}}}};
        Tally t{"Manual after an Ollie is really held, landing shape "+std::to_string(shape)};
        for(auto ti:timings())for(unsigned at=0;at<700;at+=13) {
            World w;
            w.time=ti;
            w.landing=shapes[shape];
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{460+at,520+at,0,29200},{520+at,600+at,0,-29200}},n);
            };
            w.run(56);
            if(w.jumps.empty())continue;
            unsigned land=w.jumps[0]/33+5+22;
            if(460+at<w.jumps[0]||600+at>land*33)continue;
            t.add(at/100*100,w.balanced[land+7]?1u:0u,tag(ti,at));
        }
    }
    {
        Tally t{"Manual after a rail pop, held on landing"};
        for(auto ti:timings())for(unsigned at=0;at<800;at+=13) {
            World w;
            w.time=ti;
            w.script.assign(120,{});
            for(unsigned k=2;k<12;++k)w.script[k]={201,2,0};
            w.script[12]={401,2,0};
            for(unsigned k=13;k<60;++k)w.script[k]={401,1,0};
            w.pad=[&](unsigned n) {
                return pads({{560,640,A},{660+at,720+at,0,29200},{720+at,800+at,0,-29200}},n);
            };
            w.run(56);
            if(w.jumps.empty()) {
                t.add(9999,0,"nopop"+tag(ti,at));
                continue;
            }
            unsigned land=w.jumps[0]/33+5+22;
            if(660+at<w.jumps[0]||800+at>land*33)continue;
            t.add(at/100*100,w.balanced[land+7]?1u:0u,tag(ti,at));
        }
    }
    for(int k=0;k<4;++k) {
        const unsigned p=k&1?B:X,q=k&2?B:X;
        Tally t{std::string("big air, still rising: ")+(p==X?"flip":"grab")+" then "+(q==X?"flip":"grab")};
        for(auto ti:timings())for(unsigned gap=k==0?330:60;gap<700;gap+=33) {
            World w;
            w.time=ti;
            w.flight=70;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{620,660,p},{620+gap,620+gap+60,q}},n);
            };
            w.run(90);
            t.add(gap/100*100,w.flips.size()+w.catches.size(),tag(ti,gap),2);
        }
    }
}
// One physics step published between reading a packet and delivering it, at
// every step of each action in turn and then at all of them. Nothing changes.
inline void between_cases() {
    struct Act {
        const char* name;
        std::vector<Hold> held;
        unsigned steps;
        bool rail;
        std::array<unsigned,4> want; // jumps, flips, grabs, Manuals held
    };
    const std::vector<Act> acts{
        {"jump",{{200,320,A}},34,false,{1,0,0,0}},
        {"flip",{{200,320,A},{640,700,X}},40,false,{1,1,0,0}},
        {"early flip",{{200,320,A},{340,400,X}},40,false,{1,1,0,0}},
        {"grab",{{200,320,A},{640,900,B}},40,false,{1,0,1,0}},
        {"Manual",{{264,324,0,29200},{324,404,0,-29200}},40,false,{0,0,0,1}},
        {"Manual from the air",{{200,320,A},{700,760,0,29200},{760,840,0,-29200}},60,false,{1,0,0,1}},
        {"rail jump",{{560,640,A}},50,true,{1,0,0,0}},
        {"rail jump and Manual",{{560,640,A},{900,960,0,29200},{960,1040,0,-29200}},70,true,{1,0,0,1}},
    };
    for(const auto& act:acts)for(unsigned poll:{8u,16u,30u})for(unsigned offset:{0u,poll/2})for(unsigned step=1;step<=act.steps;++step) {
        World w;
        w.time.poll=poll;
        w.time.offset=offset;
        if(act.rail) {
            w.script.resize(80);
            for(unsigned k=2;k<12;++k)w.script[k]={201,2,0};
            for(unsigned k=12;k<50;++k)w.script[k]={401,1,0};
        }
        w.pad=[&](unsigned n) {
            return pads(act.held,n);
        };
#if defined(DINGOSDK_DEV_TOOLS)
        fixture::shoulder_diagnostics.clear();
#endif
        w.every_between=step==act.steps;
        w.between={step};
        w.run(act.steps);
        const std::array<unsigned,4> got{static_cast<unsigned>(w.jumps.size()),static_cast<unsigned>(w.flips.size()),
            static_cast<unsigned>(w.catches.size()),w.held_manual()?1u:0u};
        if(got!=act.want)std::cerr<<act.name<<" poll "<<poll<<" step "<<step<<": "<<got[0]<<got[1]<<got[2]<<got[3]<<'\n';
        check(got==act.want,"a step between reading and delivering a packet changes nothing");
#if defined(DINGOSDK_DEV_TOOLS)
        // The log names a late packet only when a Manual was being delivered.
        const auto late=std::ranges::count_if(fixture::shoulder_diagnostics,[](const auto& line) {
            return line.starts_with("ARCADE LATE PACKET:");
        });
        check(act.want[3]?!w.every_between || late>0:late==0,"a late Manual packet is written down");
#endif
    }
}
// The same for what the plugin reads afterwards: RT and Y presses with their
// origins, the rail answer for a held Y, and a turn passed on to the game.
inline void between_read_cases() {
    struct Act {
        const char* name;
        std::vector<Hold> held;
        std::array<unsigned,2> trigger,turn;
        unsigned steps,ground; // 0 flat, 1 off a ledge onto a rail, 2 off a ledge
    };
    const std::vector<Act> acts{
        {"RT in a jump",{{200,320,A}},{700,840},{},46,0},
        {"RT off a ledge",{},{300,440},{},46,2},
        {"RT at takeoff",{{200,320,A}},{330,470},{},46,0},
        {"RT at the landing",{{200,320,A}},{1080,1220},{},60,0},
        {"RT with a grab held",{{200,320,A},{560,1000,B}},{700,840},{},50,0},
        {"grab through the landing",{{200,320,A},{640,1700,B}},{},{},64,0},
        {"spin and flip",{{200,320,A},{560,620,X}},{},{420,1050},60,0},
        {"spin and grab",{{200,320,A},{560,900,B}},{},{420,1050},60,0},
        {"Y onto a rail",{{300,900,Y}},{},{},50,1},
        {"Y held past a rail",{{300,1700,Y}},{},{},60,1},
        {"Y on a drop",{{420,1300,Y}},{},{},50,2},
    };
    for(const auto& act:acts)for(unsigned poll:{8u,30u}) {
        const auto read=[&](unsigned step) {
            World w;
            w.time.poll=poll;
            if(act.ground) {
                w.script.resize(90);
                w.script[5]={103,1,0x4000};
                for(unsigned k=6;k<40;++k)w.script[k]={act.ground==1 && k>=20?401u:201u,k<19 || (act.ground==2 && k<39)?2u:1u,0};
                w.script[6]={200,1,0,1};
            }
            w.pad=[&](unsigned n) {
                auto p=pads(act.held,n);
                if(n>=act.trigger[0] && n<act.trigger[1])p.right_trigger=255;
                if(n>=act.turn[0] && n<act.turn[1])p.left_x=32000;
                return p;
            };
            w.every_between=step==act.steps;
            w.between={step};
            w.run(act.steps);
            std::string seen=std::to_string(w.jumps.size())+std::to_string(w.flips.size())+std::to_string(w.catches.size());
            unsigned pressed=0,turned=0;
            for(const auto& [control,rows]:w.journal)for(const auto& row:rows) {
                seen+=" c"+std::to_string(control)+(row.stamped?"+":"-");
                ++pressed;
            }
            for(const auto& [at,p]:w.sent)turned+=p.left_x!=0;
            seen+=" turned "+std::to_string(turned);
            check(pressed==act.held.size()+(act.trigger[1]?1:0) && (turned!=0)==(act.turn[1]!=0),"the press is there to be compared");
            return std::pair{seen,std::ranges::count(w.intent,static_cast<int>(cp::RailEntryDecision::allow))};
        };
        const auto level=read(0);
        for(unsigned step=1;step<=act.steps;++step) {
            const auto late=read(step);
            if(late.first!=level.first)std::cerr<<act.name<<" step "<<step<<": "<<level.first<<" to "<<late.first<<'\n';
            // The answer may start or end a step earlier or later.
            check(late.first==level.first && std::abs(late.second-level.second)<=2,"a step in between leaves what the plugin reads alone");
        }
    }
}
inline void push_cases() {
    for(unsigned hold:{20u,40u,60u,120u}) {
        Tally t{"jump tapped on the flat, held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<66;at+=5) {
            if(!polled(ti,300+at,300+at+hold))continue;
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                return pads({{300+at,300+at+hold,A}},n);
            };
            w.run(50);
            t.add(0,w.jumps.size(),tag(ti,at));
        }
    }
    // The slowest push on the Deck began 542 ms after the stick went up.
    for(unsigned lag:{40u,450u,550u,650u})for(int stick:{0,1})for(unsigned hold:{40u,120u}) {
        Tally t{"jump around our push starting "+std::to_string(lag)+" ms late, "+(stick?"stick still up":"stick let go")+", held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<520;at+=11) {
            const unsigned from=250+at;
            if(!polled(ti,from,from+hold))continue;
            World w;
            w.time=ti;
            w.drives=true;
            w.push_lag=lag;
            w.pad=[&](unsigned n) {
                return pads({{100,stick?2500u:240u,0,31998},{from,from+hold,A}},n);
            };
            w.run(70);
            if(!w.pushed_at)continue;
            t.add(at/66*66,w.jumps.size(),tag(ti,at));
        }
    }
    static const std::array<std::pair<const char*,unsigned>,5> odd{{{"LB",8},{"RB",9},{"LT",16},{"RT",17},{"Y",15}}};
    for(const auto& [name,code]:odd)for(unsigned hold:{40u,120u}) {
        Tally t{std::string("")+name+" stamped anywhere in an Ollie, held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=210;at<1500;at+=11) {
            if(!polled(ti,at,at+hold))continue;
            World w;
            w.time=ti;
            w.pad=[&](unsigned n) {
                auto p=pads({{200,320,A}},n);
                if(n>=at&&n<at+hold) {
                    if(code==16)p.left_trigger=255;
                    else if(code==17)p.right_trigger=255;
                    else p.buttons|=static_cast<std::uint16_t>(1u<<code);
                }
                return p;
            };
            w.run(60);
            const auto& j=w.journal[code];
            t.add(at/200*200,!j.empty()&&j.back().stamped?1u:0u,tag(ti,at));
        }
    }
    static const std::array<std::pair<const char*,std::array<unsigned,2>>,4> moves{{{"getting off (100 to 504)",{100,504}},{"getting on (504 to 100)",{504,100}},{"touching a wall (201 to 604)",{201,604}},{"leaving a wall (605 to 201)",{605,201}}}};
    for(const auto& [name,st]:moves)for(unsigned b:{X,B,A}) {
        Tally t{std::string("")+(b==X?"X":b==B?"B":"A")+" stamped while "+name};
        for(auto ti:timings())for(unsigned at=0;at<200;at+=7) {
            if(!polled(ti,280+at,340+at))continue;
            World w;
            w.time=ti;
            w.script.assign(100,{});
            for(unsigned k=0;k<100;++k) {
                const auto s=k<11?st[0]:st[1];
                w.script[k]={s,s==100||s==504?1u:2u,s==100?0xc000u:0u};
            }
            w.pad=[&](unsigned n) {
                return pads({{280+at,340+at,b}},n);
            };
            w.run(24);
            const auto& j=w.journal[b==X?14:b==B?13:12];
            t.add(at/33*33,!j.empty()&&j.back().stamped?1u:0u,tag(ti,at));
        }
    }
    for(unsigned b:{X,B}) {
        Tally t{std::string("")+(b==X?"flip":"grab")+" as the stance bit turns over in the air"};
        for(auto ti:timings())for(unsigned at=0;at<140;at+=7) {
            if(!polled(ti,560+at,640+at))continue;
            World w;
            w.time=ti;
            w.stance_at=20;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{560+at,640+at,b}},n);
            };
            w.run(56);
            t.add(at/33*33,b==X?w.flips.size():w.catches.size(),tag(ti,at));
        }
    }
    {
        for(unsigned hold:{60u,120u}) {
            Tally t{"Manual flicked after a flip in the same air, held "+std::to_string(hold)};
            for(auto ti:timings())for(unsigned gap=0;gap<400;gap+=20) {
                World w;
                w.time=ti;
                w.flight=30;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{600,640,X},{660+gap,660+gap+hold,0,29200},{660+gap+hold,740+gap+hold,0,-29200}},n);
                };
                w.run(64);
                if(w.flips.empty()) {
                    continue;
                }
                t.add(gap/50*50,w.manuals,tag(ti,gap));
            }
        }
    }
}
inline void refused_cases() {
    // Presses which must stay refused, and tricks which must not come late, twice or out of order.
    for(unsigned b:{X,B}) {
        const std::string trick=b==X?"flip":"grab";
        {
            Tally t{"never: "+trick+" pressed with A held on the ground"};
            for(auto ti:timings())for(unsigned at=210;at<380;at+=9)for(unsigned hold:{60u,300u}) {
                World w;
                w.time=ti;
                w.pad=[&](unsigned n) {
                    return pads({{200,420,A},{at,at+hold,b}},n);
                };
                w.run(56);
                if(polled(ti,at,std::min(at+hold,400u)))t.add(at/60*60,(b==X?w.flips.size():w.catches.size())?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: "+trick+" pressed with A held in the air"};
            for(auto ti:timings())for(unsigned at=0;at<250;at+=9) {
                World w;
                w.time=ti;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{600,1000,A},{640+at,700+at,b}},n);
                };
                w.run(60);
                t.add(at/60*60,(b==X?w.flips.size():w.catches.size())?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: "+trick+" from the last jump in the next one"};
            for(auto ti:timings())for(unsigned at=0;at<260;at+=9) {
                World w;
                w.time=ti;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{1150+at,1190+at,b},{1500,1620,A}},n);
                };
                w.run(90);
                if(w.jumps.size()<2)continue;
                const auto& v=b==X?w.flips:w.catches;
                t.add(at/60*60,std::any_of(v.begin(),v.end(),[&](unsigned a){return a>w.jumps[1]-60;})?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: "+trick+" twice from one press"};
            for(auto ti:timings())for(unsigned at=330;at<1200;at+=13)for(unsigned hold:{40u,400u}) {
                World w;
                w.time=ti;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{at,at+hold,b}},n);
                };
                w.run(64);
                t.add(at/200*200,(b==X?w.flips.size():w.catches.size())>1?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: "+trick+" after a wipeout"};
            for(auto ti:timings())for(unsigned at=0;at<90;at+=7) {
                World w;
                w.time=ti;
                w.script.assign(120,{});
                for(unsigned k=8;k<24;++k)w.script[k]={201,2,0};
                for(unsigned k=24;k<40;++k)w.script[k]={300,2,0xc000};
                for(unsigned k=44;k<70;++k)w.script[k]={201,2,0};
                w.pad=[&](unsigned n) {
                    return pads({{24*33-60+at,24*33-20+at,b}},n);
                };
                w.run(80);
                const auto& v=b==X?w.flips:w.catches;
                t.add(at/30*30,std::any_of(v.begin(),v.end(),[&](unsigned a){return a>24*33+4;})?0u:1u,tag(ti,at));
            }
        }
    }
}
inline void answered_cases() {
    {
        {
            Tally t{"never: jump from a wipeout"};
            for(auto ti:timings())for(unsigned at=0;at<170;at+=11) {
                World w;
                w.time=ti;
                w.script.assign(120,{});
                for(unsigned k=8;k<24;++k)w.script[k]={201,2,0};
                for(unsigned k=24;k<30;++k)w.script[k]={300,2,0xc000};
                w.pad=[&](unsigned n) {
                    return pads({{24*33-60+at,24*33-20+at,A}},n);
                };
                w.run(80);
                t.add(at/60*60,w.jumps.size()?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: jump from a tap long before landing"};
            for(auto ti:timings())for(unsigned at=0;at<400;at+=11) {
                World w;
                w.time=ti;
                w.script.assign(120,{});
                for(unsigned k=8;k<34;++k)w.script[k]={201,2,0};
                w.pad=[&](unsigned n) {
                    return pads({{400+at,460+at,A}},n);
                };
                w.run(80);
                t.add(at/60*60,w.jumps.size()?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: second jump from one press"};
            for(auto ti:timings())for(unsigned at=210;at<1500;at+=13)for(unsigned hold:{40u,130u,1500u}) {
                World w;
                w.time=ti;
                w.pad=[&](unsigned n) {
                    return pads({{at,at+hold,A}},n);
                };
                w.run(110);
                t.add(hold,w.jumps.size()>1?0u:1u,tag(ti,at));
            }
        }
        for(unsigned b:{X,B,Y})for(int late:{0,1}) {
            Tally t{std::string("never: Manual flicked with ")+(b==X?"X":b==B?"B":"Y")+(late?" down, let go before landing":" down")};
            for(auto ti:timings())for(unsigned at=0;at<250;at+=11) {
                World w;
                w.time=ti;
                w.flight=34;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{620,late?860+at:1500+at,b},{660+at,720+at,0,29200},{720+at,800+at,0,-29200}},n);
                };
                w.run(70);
                const bool m=w.held_manual();
                t.add(at/60*60,m?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: Manual from aiming two tricks"};
            for(auto ti:timings())for(unsigned at=0;at<250;at+=11)for(unsigned gap:{0u,40u,120u}) {
                World w;
                w.time=ti;
                w.flight=60;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{600+at,700+at,0,29200},{640+at,680+at,X},{720+gap+at,840+gap+at,0,-29200},{760+gap+at,800+gap+at,B}},n);
                };
                w.run(96);
                const bool m=w.held_manual();
                t.add(gap,m?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: Manual under a grab held to the ground"};
            for(auto ti:timings())for(unsigned at=0;at<150;at+=11) {
                World w;
                w.time=ti;
                w.flight=40;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{620+at,680+at,0,29200},{680+at,740+at,0,-29200},{820+at,3000,B}},n);
                };
                w.run(90);
                const bool m=w.held_manual();
                t.add(at/60*60,m||w.catches.empty()?0u:1u,tag(ti,at));
            }
        }
        for(unsigned b:{X,B,Y,0u})for(unsigned gap:{8u,80u,600u}) {
            Tally t{std::string("never: Manual flicked before ")+(b==X?"a flip":b==B?"a grab":b==Y?"a grind press":"RT")+", "+std::to_string(gap)+" ms before"};
            for(auto ti:timings())for(unsigned at=0;at<300;at+=11) {
                World w;
                w.time=ti;
                w.flight=60;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{620+at,680+at,0,29200},{680+at,740+at,0,-29200},{740+gap+at,800+gap+at,b,0,b==0}},n);
                };
                w.run(100);
                const bool m=w.held_manual();
                t.add(at/60*60,m?0u:1u,tag(ti,at));
            }
        }
        for(unsigned b:{X,B,Y,0u}) {
            Tally t{std::string("never: Manual flicked before ")+(b==X?"a flip":b==B?"a grab":b==Y?"a grind press":"RT")+" just before landing"};
            for(auto ti:timings())for(unsigned at=0;at<120;at+=7) {
                World w;
                w.time=ti;
                w.script.assign(140,{});
                for(unsigned k=8;k<34;++k)w.script[k]={201,2,0};
                w.pad=[&](unsigned n) {
                    return pads({{700,760,0,29200},{760,820,0,-29200},{34*33-125+at,34*33-65+at,b,0,b==0}},n);
                };
                w.run(80);
                const bool m=w.held_manual();
                t.add(at/30*30,m?0u:1u,tag(ti,at));
            }
        }
        for(unsigned b:{X,B,Y,0u}) {
            Tally t{std::string("YES Manual flicked again after ")+(b==X?"a flip":b==B?"a grab":b==Y?"a grind press":"RT")};
            for(auto ti:timings())for(unsigned at=0;at<300;at+=11) {
                World w;
                w.time=ti;
                w.flight=60;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{620+at,680+at,0,29200},{680+at,740+at,0,-29200},{800+at,860+at,b,0,b==0},{1300+at,1360+at,0,29200},{1360+at,1420+at,0,-29200}},n);
                };
                w.run(100);
                const bool m=w.held_manual();
                t.add(at/60*60,m,tag(ti,at));
            }
        }
        for(unsigned step:{40u,60u,90u}) {
            Tally t{"ONE Manual from up, down, up, down, each "+std::to_string(step)+" ms"};
            for(auto ti:timings())for(unsigned at=0;at<260;at+=7) {
                World w;
                w.time=ti;
                w.script.assign(160,{});
                for(unsigned k=8;k<34;++k)w.script[k]={201,2,0};
                const unsigned from=34*33-step*4-120+at;
                w.pad=[&](unsigned n) {
                    return pads({{from,from+step,0,29200},{from+step,from+2*step,0,-29200},{from+2*step,from+3*step,0,29200},{from+3*step,from+4*step,0,-29200}},n);
                };
                w.run(90);
                const bool m=w.held_manual();
                t.add(at/50*50,m?w.manuals:0u,tag(ti,at));
            }
        }
        for(int kind:{0,1}) {
            Tally t{kind?"YES Manual flicked, then a spin":"YES Manual flicked, then steering"};
            for(auto ti:timings())for(unsigned at=0;at<300;at+=11) {
                World w;
                w.time=ti;
                w.flight=60;
                w.pad=[&](unsigned n) {
                    auto p=pads({{200,320,A},{620+at,680+at,0,29200},{680+at,740+at,0,-29200},{900+at,1100+at,kind?0x200u:0u}},n);
                    if(!kind && n>=900+at && n<1300+at)p.left_x=29200;
                    return p;
                };
                w.run(100);
                const bool m=w.held_manual();
                t.add(at/60*60,m,tag(ti,at));
            }
        }
        {
            Tally t{"YES Manual flicked early in a long busy fall counts"};
            for(auto ti:timings())for(unsigned at=0;at<100;at+=33)for(unsigned taps:{10u,60u}) {
                World w;
                w.time=ti;
                w.flight=220;
                std::vector<Hold> k{{200,320,A},{620+at,680+at,0,29200},{680+at,740+at,0,-29200}};
                for(unsigned i=0;i<taps;++i)k.push_back({1200+at+i*90,1240+at+i*90,(i%2)?0x100u:0x200u});
                w.pad=[&](unsigned n) {
                    return pads(k,n);
                };
                w.run(262);
                const bool m=w.held_manual();
                t.add(taps,m,tag(ti,at));
            }
        }
        {
            Tally t{"never: jump when a Manual was flicked after it"};
            for(auto ti:timings())for(unsigned at=0;at<84;at+=7) {
                World w;
                w.time=ti;
                w.script.assign(120,{});
                for(unsigned k=8;k<34;++k)w.script[k]={201,2,0};
                w.pad=[&](unsigned n) {
                    return pads({{880+at,920+at,A},{930+at,980+at,0,29200},{980+at,1040+at,0,-29200}},n);
                };
                w.run(70);
                t.add(at/30*30,w.jumps.size()?0u:1u,tag(ti,at));
            }
        }
        {
            Tally t{"never: rail without Y"};
            for(auto ti:timings())for(int k=0;k<3;++k) {
                World w;
                w.time=ti;
                w.pad=[&](unsigned n) {
                    auto p=pads({{200,320,A},{600,900,k==1?X:k==2?B:0}},n);
                    return p;
                };
                w.run(60);
                bool a=false;
                for(int v:w.intent)a|=v==3;
                t.add(k,a?0u:1u,tag(ti,k));
            }
        }
        {
            Tally t{"never: rail after Y is let go"};
            for(auto ti:timings())for(unsigned at=0;at<300;at+=11) {
                World w;
                w.time=ti;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{500+at,640+at,Y}},n);
                };
                w.run(60);
                bool a=false;
                for(unsigned k=0;k<w.intent.size();++k)a|=w.intent[k]==3 && k*33>640+at+70;
                t.add(at/60*60,a?0u:1u,tag(ti,at));
            }
        }
        {
            // The slowest catch on the Deck came 1,091 ms after Y went down.
            Tally t{"rail caught 1,650 ms after Y went down, Y still held"};
            for(auto ti:timings())for(unsigned at=0;at<66;at+=6) {
                World w;
                w.time=ti;
                w.script.assign(120,{});
                for(unsigned k=6;k<70;++k)w.script[k]={201,2,0};
                w.pad=[&](unsigned n) {
                    return pads({{230+at,3000,Y}},n);
                };
                w.run(70);
                const unsigned k=(230+at+1650)/33;
                t.add(at,w.intent.size()>k&&w.intent[k]==3?1u:0u,tag(ti,at));
            }
        }
        {
            Tally t{"never: second rail from one held Y"};
            for(auto ti:timings())for(unsigned pop=20;pop<30;++pop) {
                World w;
                w.time=ti;
                w.script.assign(120,{});
                for(unsigned k=6;k<14;++k)w.script[k]={201,2,0};
                for(unsigned k=14;k<pop;++k)w.script[k]={401,1,0};
                for(unsigned k=pop;k<pop+20;++k)w.script[k]={201,2,0};
                w.pad=[&](unsigned n) {
                    return pads({{230,3000,Y}},n);
                };
                w.run(70);
                bool a=false;
                for(unsigned k=pop;k<w.intent.size();++k)a|=w.intent[k]==3;
                t.add(pop,a?0u:1u,tag(ti,pop));
            }
        }
        {
            Tally t{"never: held trick from a button let go in a stall"};
            for(auto ti:timings())for(unsigned k=15;k<24;++k) {
                World w;
                w.time=ti;
                w.stalls={k};
                w.stall_ms=140;
                const unsigned at=k*33-20;
                w.pad=[&](unsigned n) {
                    return pads({{200,320,A},{at,at+60,Y}},n);
                };
                w.run(60);
                bool a=false;
                for(unsigned i=k+6;i<w.intent.size();++i)a|=w.intent[i]==3;
                t.add(k,a?0u:1u,tag(ti,k));
            }
        }
    }
}
inline void manual_jump_cases() {
    for(unsigned hold:{40u,100u,300u,900u}) {
        Tally jump{"jump out of a Manual, A held "+std::to_string(hold)},drag{"the board brakes in a Manual while A is held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<200;at+=11) {
            World w;
            w.time=ti;
            w.flight=20;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{620,680,0,29200},{680,740,0,-29200},{1900+at,1900+at+hold,A}},n);
            };
            w.run((2600+hold)/33);
            if(!polled(ti,1900+at,1900+at+hold))continue;
            const bool out=w.jumps.size()==2 && w.jumps[1]>1900+at+hold && w.jumps[1]<=1900+at+hold+240;
            jump.add(at/60*60,out,tag(ti,at));
            drag.add(at/60*60,w.drags<=5?1u:0u,tag(ti,at));
        }
    }
    for(unsigned hold:{300u,900u}) {
        Tally t{"Manual flicked in the air, then A held through the landing for "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<120;at+=9) {
            World w;
            w.time=ti;
            w.script.assign(160,{});
            for(unsigned k=8;k<34;++k)w.script[k]={201,2,0};
            w.pad=[&](unsigned n) {
                return pads({{700,760,0,29200},{760,820,0,-29200},{34*33-200+at,34*33-200+at+hold,A}},n);
            };
            w.run(90);
            const bool m=w.held_manual();
            t.add(at/30*30,(m?1u:0u)+(w.jumps.size()==1?1u:0u),tag(ti,at),2);
        }
    }
    // A second Manual: out of a Manual with an Ollie and into the next.
    for(int shape:{0,1,2,3,4,5,6,7})for(unsigned hold:{100u,200u}) {
        Tally t{"Manual, Ollie, Manual, landing "+std::string(shape==0?"level":shape==1?"turning":shape==2?"rear then front":shape==3?"rear truck":shape==4?"front truck":shape==5?"level, front, level":shape==6?"rear, level, front, level":"rear, then front for four steps")+", A held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<200;at+=9) {
            World w;
            w.time=ti;
            w.flight=20;
            if(shape==1)w.landing={{101,1,0xc000},{101,1,0xc000},{100,1,0xc000}};
            if(shape==2)w.landing={{100,1,0x4000},{100,1,0x8000},{100,1,0xc000}};
            if(shape==3)w.landing={{100,1,0x4000},{100,1,0xc000}};
            if(shape==4)w.landing={{100,1,0x8000},{100,1,0xc000}};
            if(shape==7)w.landing={{100,1,0x4000},{100,1,0x8000},{100,1,0x8000},{100,1,0x8000},{100,1,0x8000},{100,1,0xc000}};
            if(shape==6)w.landing={{100,1,0x4000},{100,1,0xc000},{100,1,0x8000},{100,1,0xc000}};
            if(shape==5)w.landing={{100,1,0xc000},{100,1,0x8000},{100,1,0xc000}};
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{620,680,0,29200},{680,740,0,-29200},{1900+at,1900+at+hold,A},{2350+at,2420+at,0,29200},{2460+at,2530+at,0,-29200}},n);
            };
            w.run(130);
            if(w.jumps.size()<2)continue;
            const unsigned land=w.jumps[1]/33+5+20;
            t.add(at/60*60,w.balanced[land+8] && w.balanced[land+14]?1u:0u,tag(ti,at));
        }
    }
    for(unsigned b:{X,B})for(int from:{0,1})for(unsigned hold:{100u}) {
        Tally t{std::string("")+(b==X?"flip":"grab")+" in an Ollie out of a Manual"+(from?", then a Manual":"")};
        for(auto ti:timings())for(unsigned at=0;at<420;at+=9) {
            World w;
            w.time=ti;
            w.flight=24;
            w.pad=[&](unsigned n) {
                auto k=std::vector<Hold>{{200,320,A},{620,680,0,29200},{680,740,0,-29200},{1900,1900+hold,A},{2200+at,2260+at,b}};
                if(from) {
                    k.push_back({2700+at/4,2770+at/4,0,29200});
                    k.push_back({2810+at/4,2880+at/4,0,-29200});
                }
                return pads(k,n);
            };
            w.run(116);
            if(w.jumps.size()<2)continue;
            const auto& v=b==X?w.flips:w.catches;
            const unsigned land=w.jumps[1]/33+5+24;
            t.add(at/60*60,(v.size()==1?1u:0u)+(from?(w.balanced[land+8] && w.balanced[land+14]?1u:0u):0u),tag(ti,at),from?2:1);
        }
    }
    {
        Tally t{"held Y in an Ollie out of a Manual"};
        for(auto ti:timings())for(unsigned at=0;at<420;at+=9) {
            World w;
            w.time=ti;
            w.flight=24;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{620,680,0,29200},{680,740,0,-29200},{1900,2000,A},{2200+at,3300,Y}},n);
            };
            w.run(100);
            if(w.jumps.size()<2)continue;
            bool a=true;
            for(unsigned k=(2200+at)/33+6;k<w.jumps[1]/33+5+22;++k)a&=w.intent[k]==3;
            t.add(at/60*60,a,tag(ti,at));
        }
    }
}
inline void rail_end_cases() {
    // A short rail, A down on it and let go around its end.
    const auto end_rail=[](World& w) {
        w.script.assign(100,{});
        for(unsigned k=2;k<12;++k)w.script[k]={201,2,0};
        for(unsigned k=12;k<15;++k)w.script[k]={401,1,0};
        w.script[15]={403,1,0};
        for(unsigned k=16;k<19;++k)w.script[k]={701,1,0};
        for(unsigned k=19;k<22;++k)w.script[k]={200,1,0};
    };
    for(unsigned from:{0u,40u,80u}) {
        Tally t{"A down "+std::to_string(from)+" ms into a short rail, let go before its end"},l{"A down "+std::to_string(from)+" ms into a short rail, let go in the 66 ms after it"};
        for(auto ti:timings())for(unsigned up=from+40;up<198;up+=6) {
            World w;
            w.time=ti;
            end_rail(w);
            w.pad=[&](unsigned n) {
                return pads({{396+from,396+up,A}},n);
            };
            w.run(40);
            (up<132?t:l).add(up/20*20,w.jumps.size(),tag(ti,up));
        }
    }
    // The same button carried on past the rail and its short drop. Crouched, the skater waits for the ground.
    for(unsigned part:{0u,1u}) {
        Tally t{part?"A held off a short rail, let go once riding again":"never: A held off a short rail, let go in the drop"};
        for(auto ti:timings())for(unsigned from:{0u,40u})for(unsigned up=part?360u:245u;up<(part?700u:320u);up+=11) {
            World w;
            w.time=ti;
            end_rail(w);
            w.pad=[&](unsigned n) {
                return pads({{396+from,396+up,A}},n);
            };
            w.run(56);
            t.add(up/40*40,w.jumps.size(),tag(ti,up),part);
        }
    }
    {
        Tally t{"never: A held off a short rail and never let go"};
        for(auto ti:timings())for(unsigned from:{0u,40u,80u}) {
            World w;
            w.time=ti;
            end_rail(w);
            w.pad=[&](unsigned n) {
                return pads({{396+from,9000,A}},n);
            };
            w.run(60);
            t.add(from,w.jumps.size(),tag(ti,from),0);
        }
    }
    {
        Tally t{"never: a second jump after one let go at a rail's end"};
        for(auto ti:timings())for(unsigned up=60;up<180;up+=6) {
            World w;
            w.time=ti;
            end_rail(w);
            w.pad=[&](unsigned n) {
                return pads({{396,396+up,A}},n);
            };
            w.run(90);
            t.add(up,w.jumps.size()>1?1u:0u,tag(ti,up),0);
        }
    }
    for(unsigned b:{X,B}) {
        Tally t{std::string("")+(b==X?"flip":"grab")+" after a jump let go at a rail's end"};
        for(auto ti:timings())for(unsigned at=0;at<300;at+=13) {
            World w;
            w.time=ti;
            w.flight=20;
            end_rail(w);
            w.pad=[&](unsigned n) {
                return pads({{396,396+130,A},{396+190+at,396+250+at,b}},n);
            };
            w.run(60);
            if(w.jumps.empty())continue;
            t.add(at/60*60,(b==X?w.flips:w.catches).size(),tag(ti,at));
        }
    }
    // The same over the edge of the ground.
    const auto ledge=[](World& w) {
        w.script.assign(120,{});
        w.script[14]={200,1,0};
        for(unsigned k=15;k<27;++k)w.script[k]={201,2,0};
    };
    for(unsigned part:{0u,1u,2u}) {
        Tally t{part==0?"never: A held over an edge, let go in the air":part==1?"A held over an edge, let go once riding again":"never: A held over an edge and never let go"};
        for(auto ti:timings())for(unsigned from:{250u,330u,400u})for(unsigned up=0;up<260;up+=13) {
            World w;
            w.time=ti;
            ledge(w);
            const unsigned end=part==0?500+up/2:part==1?940+up:9000;
            w.pad=[&](unsigned n) {
                return pads({{from,end,A}},n);
            };
            w.run(60);
            t.add(up/40*40,w.jumps.size(),tag(ti,up),part==1);
        }
    }
    {
        Tally t{"never: flip pressed with A held over an edge"};
        for(auto ti:timings())for(unsigned at=0;at<300;at+=13) {
            World w;
            w.time=ti;
            ledge(w);
            w.pad=[&](unsigned n) {
                return pads({{330,1200,A},{500+at,560+at,X}},n);
            };
            w.run(60);
            t.add(at/60*60,w.flips.size(),tag(ti,at),0);
        }
    }
    // A flip as the rail pop's own selection ends, off a long rail and off a short one's end.
    for(unsigned b:{X,B})for(bool end:{false,true}) {
        Tally t{std::string("")+(b==X?"flip":"grab")+(end?" as a pop from a rail's end is retired":" as a rail pop is retired")};
        for(auto ti:timings())for(unsigned at=0;at<200;at+=5)for(unsigned tk:{0u,3u,6u,9u,12u,18u,24u}) {
            World w;
            w.time=ti;
            w.time.take=tk;
            w.flight=20;
            end_rail(w);
            if(!end)for(unsigned k=15;k<60;++k)w.script[k]={401,1,0};
            w.pad=[&](unsigned n) {
                return pads({{396,526,A},{740+at,800+at,b}},n);
            };
            w.run(44);
            if(w.jumps.size()!=1)continue;
            t.add(at/40*40,(b==X?w.flips:w.catches).size(),tag(ti,at)+"+"+std::to_string(tk));
        }
    }
    // Rail, jump, Manual flicked in the air, then the next jump held from before the landing until the lip.
    for(unsigned hold:{500u,700u,1800u})for(int kind=0;kind<3;++kind) {
        Tally t{std::string("")+(kind==0?"Manual":kind==1?"second jump":"braking")+" with A held "+std::to_string(hold)+" from before the landing, after a rail jump"};
        for(auto ti:timings())for(unsigned at=0;at<340;at+=11) {
            World w;
            w.time=ti;
            w.flight=22;
            w.landing={{100,1,0xc000}};
            end_rail(w);
            for(unsigned k=15;k<60;++k)w.script[k]={401,1,0};
            w.pad=[&](unsigned n) {
                return pads({{396,632,A},{832,892,0,-29200},{952,1052,0,29200},{1080+at,1080+at+hold,A}},n);
            };
            w.run(1080/33+(at+hold)/33+30);
            if(w.jumps.empty() || w.jumps[0]>800)continue;
            const unsigned land=w.jumps[0]/33+4+22+1;
            if(1080+at+hold<land*33+260)continue;
            t.add(at/33*33,kind==0?(w.balanced[land+6]?1u:0u):kind==1?(w.jumps.size()==2?1u:0u):(w.drags>4?0u:1u),tag(ti,at));
        }
    }
    // The launch takes the request, then ends without the flip.
    for(bool heard:{false,true})for(unsigned hold:{40u,160u}) {
        Tally t{std::string("flip its launch ")+(heard?"writes down":"accepts")+" and never takes, held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<330;at+=11) {
            World w;
            w.time=ti;
            w.deaf=true;
            w.heard=heard;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{520+at,520+at+hold,X}},n);
            };
            w.run(56);
            if(w.jumps.size()!=1)continue;
            t.add(at/33*33,w.flips.size(),tag(ti,at));
        }
    }
}
// A flip in an ordinary Ollie has about 0.3 s to turn once the launch takes it.
// The game's own gesture in the air needs 0.55 s, more than is left by then, so
// the launch itself has to take every flip pressed while the board still rises.
inline void launch_cases() {
    for(unsigned hold:{40u,84u}) {
        Tally t{"flip the launch itself takes, Ollie still rising, held "+std::to_string(hold)};
        for(auto ti:timings())for(unsigned at=0;at<250;at+=11) {
            World w;
            w.time=ti;
            w.launch_steps=4;
            w.pad=[&](unsigned n) {
                return pads({{200,320,A},{520+at,520+at+hold,X}},n);
            };
            w.run(56);
            if(w.jumps.size()!=1)continue;
            t.add(at/33*33,w.ids.size()==1 && w.flips.size()==1 && w.flips[0]<=520+at+66,tag(ti,at));
        }
    }
}
// AC325 and AC326: eleven Kickflips in flat Ollies, by milliseconds from the
// takeoff to X. The first three came out, the next six never did, and the last
// two came from the slower gesture in the air and were still turning at the
// landing, 445 and 462 ms after the press.
inline void deck_kickflip_cases() {
    Tally t{"Kickflips of AC325 and AC326 their own launch takes"};
    for(auto ti:timings())for(unsigned at:{59u,162u,165u,114u,155u,170u,209u,235u,262u,330u,349u}) {
        World w;
        w.time=ti;
        w.launch_steps=4;
        w.flight=20;
        unsigned x=~0u/2;
        w.pad=[&](unsigned n) {
            if(w.took_off && x==~0u/2)x=w.took_off+at;
            return pads({{200,400,A},{x,x+80,X}},n);
        };
        w.run(60);
        t.add(at,w.jumps.size()==1 && w.ids.size()==1 && w.flips.size()==1 && w.flips[0]<=x+66,tag(ti,at));
    }
}
// High over a ramp the launch is long over while the board still rises, so the
// gesture in the air has to come at once. It has the time to turn there.
inline void high_flip_cases() {
    Tally t{"flip in a high jump, after its launch, comes at once"};
    for(auto ti:timings())for(unsigned at=0;at<250;at+=11) {
        World w;
        w.time=ti;
        w.launch_steps=4;
        w.flight=50;
        w.pad=[&](unsigned n) {
            return pads({{200,320,A},{1000+at,1080+at,X}},n);
        };
        w.run(80);
        if(w.jumps.size()!=1)continue;
        t.add(at/33*33,w.flips.size()==1 && w.flips[0]<=1000+at+66,tag(ti,at));
    }
}
// AC329 pack5 fell: its launch had dropped 4 ms before X, the flip was asked of it
// all the same, and the gesture in the air came 0.2 s late. In six of six such
// flips the launch never answered.
inline void dropped_launch_cases() {
    Tally t{"flip after the game dropped the launch comes at once"};
    for(auto ti:timings())for(unsigned drop:{3u,4u,5u})for(unsigned at=0;at<200;at+=11) {
        World w;
        w.time=ti;
        w.launch_steps=4;
        w.launch_drops=drop;
        w.flight=20;
        unsigned x=~0u/2;
        w.pad=[&](unsigned n) {
            if(w.took_off && x==~0u/2)x=w.took_off+drop*33+at;
            return pads({{200,400,A},{x,x+80,X}},n);
        };
        w.run(60);
        if(w.jumps.size()!=1)continue;
        t.add(at/33*33,w.flips.size()==1 && w.flips[0]<=x+66,tag(ti,at));
    }
}
// AC409 try 38 fell: the jump was not recognised in the one read that judged X, so the
// slow gesture in the air came while the launch was still open. A step can overtake
// that read, which leaves it without an answer until the next.
inline void unrecognised_jump_cases() {
    Tally t{"flip whose first read can't name the jump still goes to the launch"};
    for(auto ti:timings())for(unsigned blind:{8u,20u,33u})for(unsigned at=40;at<300;at+=13) {
        World w;
        w.time=ti;
        w.launch_steps=4;
        w.flight=22;
        unsigned x=~0u/2;
        w.pad=[&](unsigned n) {
            if(w.took_off && x==~0u/2)x=w.took_off+at;
            if(n>=x && n<x+blind)fixture::actor_trick.reset();
            return pads({{200,400,A},{x,x+60,X}},n);
        };
        w.run(60);
        t.add(at,w.jumps.size()==1 && w.ids.size()==1 && w.started.size()==1,tag(ti,at));
    }
}
// Jumps from AC409 by their height and speed in the first step off the ground. The
// launch turns the board within 0.3 s. A short crouch leaves less than that near its
// top: the press is a plain Ollie there, and a flip everywhere else.
inline void short_crouch_flip_cases() {
    const auto position=fixture::redirect_position;
    const auto velocity=fixture::motion_velocity;
    const bool redirected=fixture::redirect_pose;
    fixture::redirect_pose=true;
    for(const bool low:{true,false}) {
        Tally early{std::string("flip in the air a jump still has, short crouch ")+(low?"yes":"no")};
        Tally late{std::string("flip too late for its jump is left out, short crouch ")+(low?"yes":"no")};
        for(auto ti:timings())for(unsigned at:{60u,150u,200u,240u,365u,385u,400u}) {
            World w;
            w.time=ti;
            w.launch_steps=4;
            w.flight=low?19:22;
            w.tune=[](cp::Definition& def) {def.observe_motion=true;};
            unsigned x=~0u/2;
            w.pad=[&](unsigned n) {
                if(w.took_off && x==~0u/2)x=w.took_off+at;
                const float t=w.took_off && n>=w.took_off?static_cast<float>(n-w.took_off)*.001f:0;
                const float rise=low?2.53f:3.03f,start=low?.168f:.194f;
                const bool up=w.took_off && start+rise*t-4.905f*t*t>0;
                fixture::redirect_position[1]=up?start+rise*t-4.905f*t*t:0;
                fixture::motion_velocity[1]=up?rise-9.81f*t:0;
                return pads({{200,low?300u:450u,A},{x,x+60,X}},n);
            };
            w.run(60);
            if(w.jumps.size()!=1)continue;
            if(at<=240)early.add(at,w.ids.size()==1 && w.started.size()==1,tag(ti,at));
            else if(low)late.add(at,w.ids.empty() && w.flips.empty(),tag(ti,at));
            else late.add(at,w.started.size()<=1,tag(ti,at));
        }
    }
    fixture::redirect_position=position;
    fixture::motion_velocity=velocity;
    fixture::redirect_pose=redirected;
}
inline void cases() {
    catalog();
    air_cases();
    early_cases();
    push_cases();
    between_cases();
    between_read_cases();
    refused_cases();
    answered_cases();
    manual_jump_cases();
    rail_end_cases();
    launch_cases();
    deck_kickflip_cases();
    dropped_launch_cases();
    unrecognised_jump_cases();
    short_crouch_flip_cases();
    high_flip_cases();
}
}
