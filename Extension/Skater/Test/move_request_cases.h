#pragma once
// The game's own moves, asked for by name, and two presses for one flip. The
// stand-in below answers as the game was seen to: a hand or a front foot first,
// then the plant, and only for the right buttons and options.
#include "lost_press_world.h"
#include "Engine/Game/Skater/body_flip_signs.h"
#include "body_flip_turn_cases.h"
namespace plant_fixture {
using namespace dingosdk;
bool loaded=true,left{},right{},can{},no_comply{},boneless{};
unsigned foot{},hand{},slide{};
std::uint16_t last_buttons{};
std::array<bool,3> options{};
bool held{};
// A body flip, as the game's own code starts one: a hand on the board, the
// stick far enough up or down, and enough air. It starts once a flight and then
// turns by itself. Hands off before the skater is falling and upright: a fall.
float turned{},speed{};// How far the skater has turned over, in degrees, and how fast.
float facing{};       // The board at the takeoff: 0 is level, -90 up a wall.
bool back{},assist{},hands_off{};
float landed_at{};
bool turning{},turned_once{},asked{},fell{};
bool rolled{};        // The stick was off to a side as it started.
unsigned hands{};     // Steps with a trigger down.
unsigned flown{};     // Steps in this flight so far.
unsigned least_air=24;// The shortest flight it turns over in.
int far_enough=20000; // How far up or down the stick has to be.
bool board_read=true,signs_read=true,falling{};
std::uint64_t option_lag=30;
unsigned releases{};
std::uint64_t unread_from{},unread_to{}; // No read of the game's state succeeds in between.
void reset() {
    unread_from=unread_to=0;
    loaded=true;left=right=can=no_comply=boneless=held=false;foot=hand=slide=0;last_buttons=0;options={};option_lag=30;releases=0;
    turned=speed=facing=0;back=assist=hands_off=false;turning=turned_once=asked=fell=rolled=falling=false;hands=flown=0;least_air=24;far_enough=20000;board_read=signs_read=true;
}
}
namespace dingosdk::native_moves {
void tick(std::uintptr_t,bool) noexcept {}
bool available() noexcept {return plant_fixture::loaded;}
moves::PlantObservation observe(const NoBailSkater&,std::uint64_t now,std::uint64_t step) noexcept {
    using namespace plant_fixture;
    moves::PlantObservation seen;
    if(!loaded || (now>=unread_from && now<unread_to))return seen;
    seen.valid=true;seen.can_no_comply=can;seen.no_comply=no_comply;seen.boneless=boneless;
    seen.left_hand=left;seen.right_hand=right;seen.grab=left?1:right?2:0;
    seen.state=fixture::diagnostic_sample.state;seen.at=now;seen.step=step;return seen;
}
bool hold_options(const std::array<bool,3>& values,std::uint64_t since,std::uint64_t now) noexcept {
    plant_fixture::options=values;plant_fixture::held=true;
    return now>=since+plant_fixture::option_lag;
}
moves::BodyObservation body(const NoBailSkater&) noexcept {
    using namespace plant_fixture;
    moves::BodyObservation seen;
    if(!signs_read)return seen;
    seen.valid=true;seen.asked=asked;seen.hands=hands>0;seen.turning=turning;seen.climb=falling?-2.f:2.f;
    seen.assist=assist;
    if(board_read) {
        const float a=(facing+(back?-turned:turned))*3.14159265f/180;
        seen.up=std::cos(a);
        seen.axes=std::array<float,6>{0,std::cos(a),std::sin(a),0,-std::sin(a),std::cos(a)};
    }
    return seen;
}
void release_options() noexcept {plant_fixture::held=false;++plant_fixture::releases;}
}
namespace survey {
using MovePhase=dingosdk::moves::Phase;
inline cp::Rule move_rule(const char* name,std::initializer_list<input::ControlToken> steps,unsigned ms,unsigned pri=0) {
    cp::Rule r;
    r.action=cp::Action::move;
    r.move=dingosdk::moves::find(name)->id;
    r.pattern.required_tags=2;
    r.pattern.forbidden_tags=8;
    r.pattern.priority=static_cast<std::uint16_t>(pri);
    r.pattern.window_ms=ms;
    r.pattern.count=0;
    for(const auto& step:steps)r.pattern.steps[r.pattern.count++]=step;
    return r;
}
inline void plant_rules(cp::Definition& d) {
    const input::ControlToken up{input::ControlSource::direction,8,input::ControlEdge::press};
    const input::ControlToken let_go{input::ControlSource::direction,8,input::ControlEdge::release};
    const input::ControlToken a{input::ControlSource::buttons,12,input::ControlEdge::press};
    const input::ControlToken down{input::ControlSource::direction,2,input::ControlEdge::press};
    const input::ControlToken rb{input::ControlSource::buttons,9,input::ControlEdge::press};
    for(auto& rule:d.rules)rule.pattern.priority=static_cast<std::uint16_t>(rule.pattern.priority+2);
    d.rules.push_back(move_rule("boneless",{up,let_go,up,let_go,a},500));
    d.rules.push_back(move_rule("no_comply",{up,let_go,a},300,1));
    d.rules.push_back(move_rule("powerslide_backside",{down,down,rb},500));
}
// Steps a plant or slide forward by what the pad gives the game in this step.
inline void game_moves(World& w,unsigned row,const input::PadOutput& out) {
    using namespace plant_fixture;
    const auto now=w.at(row);
    if(now.state==602)return;
    if(now.state==201) {left=right=can=no_comply=boneless=false;foot=hand=0;last_buttons=out.buttons;return;}
    const bool fresh=(out.buttons&0x1000u) && !(last_buttons&0x1000u);
    const auto leave=[&](unsigned planted) {
        unsigned k=row+1;
        for(unsigned i=0;i<planted;++i)w.jumped[k++]={602,1,0xc000};
        for(unsigned i=0;i<w.flight;++i)w.jumped[k++]={201,2,0};
        for(unsigned i=0;i<60;++i)w.jumped[k++]={};
    };
    if(now.state==100) {
        const bool swapped=held && options[0] && options[1] && options[2];
        const bool feet=!w.pushed_at || row>=w.pushed_at+43; // A push keeps them 1.43 s.
        foot=feet && swapped && (out.buttons&0x1000u)?foot+1:0;
        can=foot>=2 && foot<20;
        if(can && out.right_y<=-20000 && !no_comply) {no_comply=true;leave(3);}
        const bool trigger=(out.left_trigger>30)!=(out.right_trigger>30);
        hand=trigger && !(w.push_feet && w.pushed_at && row<w.pushed_at+w.push_feet)?hand+1:0;
        left=hand>=2 && out.left_trigger>30;right=hand>=2 && out.right_trigger>30;
        if((left || right) && fresh && !swapped) {boneless=true;leave(3);}
    }
    const bool diagonal=out.left_y<-20000 && std::abs(static_cast<int>(out.left_x))>20000;
    slide=diagonal?slide+1:0;
    if(slide>=2)w.jumped[row+1]={101,1,0xc000};
    last_buttons=out.buttons;
}
struct MoveRun {
    World world;
    std::vector<std::string> phases;
    std::map<unsigned,input::PadOutput> owned;
    explicit MoveRun(Timing timing) {
        plant_fixture::reset();
        world.time=timing;world.tune=plant_rules;world.moves=game_moves;
        world.polled=[this](unsigned now) {
            const auto s=cp::status("survey");
            if(!s || s->move.move==dingosdk::moves::Id::none)return;
            const auto text=std::string(dingosdk::moves::find(s->move.move)->name)+" "+dingosdk::moves::phase_name(s->move.phase);
            if(phases.empty() || phases.back()!=text)phases.push_back(text);
            (void)now;
        };
    }
    std::string told() const {
        std::string all;
        for(const auto& phase:phases)all+=(all.empty()?"":", ")+phase;
        return all;
    }
};
inline void expect(const char* what,const std::string& got,const std::string& want,const std::string& where) {
    if(got!=want)std::cerr<<what<<" "<<where<<": \""<<got<<"\", not \""<<want<<"\"\n";
    check(got==want,what);
}
constexpr unsigned Up=0x1,Down=0x2,RB=0x200;
inline void plant_cases() {
    for(auto ti:timings())for(unsigned at=0;at<99;at+=11) {
        {
            MoveRun r(ti);
            r.world.pad=[at](unsigned n){return pads({{200+at,260+at,Up},{320+at,400+at,A}},n);};
            r.world.run(60);
            expect("Up, A is a No Comply",r.told(),"no_comply preparing, no_comply entered",tag(ti,at));
            check(r.world.jumps.empty() && !plant_fixture::held,"no Ollie comes with it, and the options are given back");
        }
        {
            MoveRun r(ti);
            r.world.pad=[at](unsigned n){return pads({{200+at,250+at,Up},{300+at,350+at,Up},{420+at,500+at,A}},n);};
            r.world.run(60);
            expect("Up, Up, A is a Boneless",r.told(),"boneless preparing, boneless entered",tag(ti,at));
            check(r.world.jumps.empty() && !plant_fixture::held,"no Ollie comes with it");
        }
        {
            MoveRun r(ti); // A held Up is how some players ride: that stays an Ollie.
            r.world.pad=[at](unsigned n){return pads({{200+at,700+at,Up},{320+at,440+at,A}},n);};
            r.world.run(60);
            check(r.phases.empty() && r.world.jumps.size()==1,"A under a held Up is an ordinary Ollie");
        }
        {
            MoveRun r(ti); // A flip out of the plant's own flight.
            r.world.pad=[at](unsigned n){return pads({{200+at,260+at,Up},{320+at,400+at,A},{760+at,840+at,X}},n);};
            r.world.run(60);
            check(r.world.flips.size()==1,"a flip still works after a plant");
        }
    }
}
// AC409 job 42: the game did the Boneless and the DLL called it refused, so it never
// scored. A read that meets the game changing state gives nothing, and the plant is such
// a change. Unread for good, the move still ends. It starts while nothing changes.
inline void unread_plant_cases() {
    for(auto ti:timings())for(const bool twice:{true,false})for(unsigned from=470;from<760;from+=7)for(unsigned length:{17u,60u,600u}) {
        MoveRun r(ti);
        plant_fixture::unread_from=1000+from;plant_fixture::unread_to=1000+from+length;
        r.world.pad=[twice](unsigned n) {
            return twice?pads({{200,250,Up},{300,350,Up},{420,500,A}},n):pads({{300,360,Up},{420,500,A}},n);
        };
        r.world.run(60);
        const std::string name=twice?"boneless":"no_comply";
        if(length<100)expect("a plant goes on through a read that fails",r.told(),name+" preparing, "+name+" entered",tag(ti,from));
        else check(r.told()==name+" preparing, "+name+" entered" || r.told()==name+" preparing, "+name+" refused","a plant that can't be read any more ends");
        check(!plant_fixture::held && std::prev(r.world.sent.end())->second==input::PadOutput{},"and the pad is the player's again");
    }
}
// Whatever stops the move, the press is an Ollie or the pad goes back.
inline void plant_refusal_cases() {
    const auto pad=[](unsigned n){return pads({{200,260,Up},{320,440,A}},n);};
    for(auto ti:timings()) {
        {
            MoveRun r(ti);plant_fixture::loaded=false;r.world.pad=pad;r.world.run(60);
            check(r.phases.empty() && r.world.jumps.size()==1,"without the game's state the press is an Ollie");
        }
        {
            MoveRun r(ti);plant_fixture::option_lag=100000;r.world.moves=nullptr;r.world.pad=pad;r.world.run(120);
            expect("options never read",r.told(),"no_comply preparing, no_comply refused",tag(ti,0));
            check(plant_fixture::releases && !plant_fixture::held,"a move that never starts gives everything back");
            check(r.world.jumps.size()==1,"and the press is an Ollie");
            const auto later=std::prev(r.world.sent.end())->second;
            check(later==input::PadOutput{},"and the pad is the player's again");
        }
        {
            MoveRun r(ti);r.world.moves=nullptr;r.world.pad=[](unsigned n){return pads({{200,250,Up},{300,350,Up},{420,500,A},{2000,2120,A}},n);};
            r.world.run(90);
            expect("a hand that never comes",r.told(),"boneless preparing, boneless refused",tag(ti,0));
            check(r.world.jumps.size()==2 && r.world.jumps[0]<1200,"the press is an Ollie soon after, and the next one jumps again");
        }
        {
            MoveRun r(ti);r.world.pad=pad; // The ground goes away under it.
            r.world.script.assign(13,Phase{});r.world.script.resize(40,Phase{201,2,0});
            r.world.moves=nullptr;r.world.run(60);
            check(r.told()=="no_comply preparing, no_comply refused" || r.phases.empty(),"riding off a ledge ends it");
        }
    }
}
// The game may never answer: no hand, no foot, no slide. Nothing may be stuck.
inline void unanswered_cases() {
    for(auto ti:timings())for(const unsigned length:{60u,120u,900u}) {
        const auto run=[&](std::vector<Hold> holds,unsigned steps=90) {
            MoveRun r(ti);r.world.moves=nullptr;
            r.world.pad=[holds](unsigned n){return pads(holds,n);};
            r.world.run(steps);
            return r;
        };
        const auto single=run({{200,260,Up},{320,320+length,A}});
        expect("a No Comply nobody answers",single.told(),"no_comply preparing, no_comply refused",tag(ti,length));
        check(single.world.jumps.size()==1 && single.world.jumps[0]<std::max(320+length,720u)+400,"its press is an Ollie, once and soon");
        const auto twice=run({{200,260,Up},{320,380,A},{500,560,A}});
        check(twice.world.jumps.size()==1,"a second press meanwhile is the same Ollie");
        const auto slide=run({{200,250,Down},{300,350,Down},{420,420+length,RB},{600,660,RB}});
        expect("a powerslide nobody answers",slide.told(),"powerslide_backside preparing, powerslide_backside refused",tag(ti,length));
        const auto again=run({{200,250,Down},{300,350,Down},{420,480,RB},{1500,1550,Down},{1600,1650,Down},{1720,1780,RB}});
        check(again.phases.size()==4,"a new try is a new powerslide");
    }
}
// A tapped stick starts an ordinary push, and the front foot is not free for
// over a second. The press must not wait for it unless the plugin says so.
inline void pushed_plant_cases() {
    for(auto ti:timings())for(const std::uint64_t wait:{std::uint64_t{0},std::uint64_t{2000}}) {
        MoveRun r(ti);
        r.world.drives=true;
        r.world.tune=[wait](cp::Definition& d) {
            plant_rules(d);
            for(auto& rule:d.rules)if(rule.move==dingosdk::moves::Id::no_comply)rule.wait_ms=wait;
        };
        r.world.pad=[](unsigned n){return pads({{200,290,0,32000},{350,430,A}},n);};
        r.world.run(90);
        if(wait)expect("a patient No Comply",r.told(),"no_comply preparing, no_comply entered",tag(ti,0));
        else check(r.phases.empty() && r.world.jumps.size()==1,"Up on the stick, then A, is an Ollie without a wait");
    }
}
// A press read in a gap, and one made just before the landing.
// AC325 pack 2: a push, then Up and A about 1.05 s after it, was an Ollie. The
// feet are free by 1.45 s, so a No Comply asked for near the end waits it out.
inline void push_then_plant_cases() {
    for(auto ti:timings())for(unsigned after=600;after<1900;after+=50) {
        MoveRun r(ti);
        r.world.drives=true;r.world.tune=plant_rules;
        r.world.pad=[after](unsigned n){return pads({{200,290,0,32000},{200+after-100,240+after-100,Up},{200+after,320+after,A}},n);};
        r.world.run(140);
        const auto told=r.told();
        const auto why="a push, then Up, A "+std::to_string(after)+" ms after it";
        if(after>=1050)expect(why.c_str(),told,"no_comply preparing, no_comply entered",tag(ti,0));
        if(after<=700)check(told.empty() && r.world.jumps.size()==1,"early in a push it is an Ollie at once");
        check(told.empty()?r.world.jumps.size()==1:told=="no_comply preparing, no_comply entered",("and never nothing at all: "+why+" "+told+" jumps "+std::to_string(r.world.jumps.size())).c_str());
    }
}
// AC325 and AC330: the stick was held up 0.82 s for the first push, which the game
// began 0.5 s after it was asked. Up and A 0.4 s after the stick was let go were an
// Ollie both times: the push was counted from its last X, not from its start.
inline void held_push_then_plant_cases() {
    for(auto ti:timings())for(const unsigned up_ms:{90u,400u,820u})for(unsigned after=1000;after<2300;after+=50) {
        MoveRun r(ti);
        r.world.drives=true;r.world.push_lag=500;r.world.tune=plant_rules;
        r.world.pad=[after,up_ms](unsigned n){return pads({{200,200+up_ms,0,32000},{200+after-100,240+after-100,Up},{200+after,320+after,A}},n);};
        r.world.run(150);
        const auto told=r.told();
        const auto why="stick up "+std::to_string(up_ms)+" ms, then Up, A at "+std::to_string(after);
        if(after>=1500 && after>=up_ms+200)expect(why.c_str(),told,"no_comply preparing, no_comply entered",tag(ti,0));
        check(told=="no_comply preparing, no_comply entered" || r.world.jumps.size()==1,("a No Comply or an Ollie, never nothing: "+why+" "+told).c_str());
    }
}
// AC375: Up, Up and A came near the end of a push. The feet were free 453 ms after
// A, and the 400 ms of waiting were over: an Ollie. Its feet were busy for 1.43 s in
// all, and the end of that is worth waiting for. Early in a push nothing changes,
// and a push that goes on and on still gives the Ollie in under a second.
inline void push_then_boneless_cases() {
    for(auto ti:timings())for(const unsigned steps:{43u,90u})for(unsigned after=600;after<1900;after+=50) {
        MoveRun r(ti);
        r.world.drives=true;r.world.push_feet=steps;r.world.tune=plant_rules;
        r.world.pad=[after](unsigned n){return pads({{200,290,0,32000},{200+after-200,240+after-200,Up},{200+after-100,240+after-100,Up},
            {200+after,320+after,A}},n);};
        r.world.run(140);
        const auto told=r.told();
        const auto why="a push of "+std::to_string(steps)+" steps, then Up, Up, A "+std::to_string(after)+" ms after it";
        const bool done=told=="boneless preparing, boneless entered";
        if(steps==43 && after>=1050)expect(why.c_str(),told,"boneless preparing, boneless entered",tag(ti,0));
        check(done?r.world.jumps.empty():r.world.jumps.size()==1 && r.world.jumps[0]<200+after+(after<800?700:1100),
            ("a Boneless or an Ollie, in time: "+why+" "+told+" "+(r.world.jumps.empty()?"none":std::to_string(r.world.jumps[0]))).c_str());
    }
}
inline void late_plant_cases() {
    for(auto ti:timings())for(unsigned at=0;at<66;at+=11) {
        MoveRun r(ti);
        r.world.between={9,10,11};
        r.world.pad=[at](unsigned n){return pads({{200+at,250+at,Up},{300+at,420+at,A}},n);};
        r.world.run(60);
        expect("No Comply across an unmatched read",r.told(),"no_comply preparing, no_comply entered",tag(ti,at));
        MoveRun air(ti);
        air.world.script.assign(12,Phase{201,2,0});
        air.world.pad=[at](unsigned n){return pads({{200+at,240+at,Up},{290+at,520+at,A}},n);};
        air.world.run(70);
        expect("No Comply pressed just before landing",air.told(),"no_comply preparing, no_comply entered",tag(ti,at));
    }
}
inline void slide_cases() {
    for(auto ti:timings())for(const unsigned length:{40u,400u,1000u}) {
        MoveRun r(ti);
        r.world.pad=[length](unsigned n){return pads({{200,250,Down},{300,350,Down},{420,420+length,RB}},n);};
        r.world.run(90);
        if(!polled(ti,420,420+length))continue;
        expect("Down, Down, RB is a powerslide",r.told(),
            "powerslide_backside preparing, powerslide_backside entered, powerslide_backside ended",tag(ti,length));
        unsigned slid=0;
        for(const auto& [k,phase]:r.world.jumped)slid+=phase.state==101?1u:0u;
        check(length<1000 || slid>=25,"it lasts as long as the button is down");
        check(std::prev(r.world.sent.end())->second==input::PadOutput{},"and ends with it");
        check(r.world.jumps.empty(),"it is no jump");
    }
}
inline void double_tap_rules(cp::Definition& d) {
    for(auto& rule:d.rules)if(rule.action==cp::Action::kickflip) {
        rule.action=cp::Action::pop_shove_it;rule.repeat_limit=1;rule.repeat_ms=0;rule.cancel_controls=0;
        rule.upgrade=cp::Action::shove_it_360;rule.upgrade_ms=150;
    }
}
inline World tapped(Timing time,std::vector<Hold> taps,bool upgrades=true,unsigned flight=30) {
    World w;w.time=time;w.flight=flight;
    w.tune=[upgrades](cp::Definition& d) {
        double_tap_rules(d);
        if(!upgrades)for(auto& rule:d.rules) {rule.upgrade.reset();rule.upgrade_ms=0;}
    };
    taps.push_back({200,320,A});
    w.pad=[taps](unsigned n){return pads(taps,n);};
    w.run(64);
    return w;
}
inline void double_tap_catalog() {
    for(const int id:{4,10})fixture::catalog->prepared.emplace_back(static_cast<std::uint8_t>(id),false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{21,0,0},{53,0,0}});
}
// The jump leaves the ground near 450 to 530 ms.
inline void single_tap_cases() {
    for(auto ti:timings())for(unsigned x=330;x<900;x+=19)for(const unsigned length:{20u,50u,100u,200u}) {
        const std::vector<Hold> tap{{x,x+length,X}};
        const auto with=tapped(ti,tap),without=tapped(ti,tap,false);
        check(with.flips==without.flips && with.started==without.started,"a single press flips exactly when it does without a second flip");
    }
}
inline void double_tap_cases() {
    // The game takes a flip within two steps and then plays it for about 460 ms,
    // longer than a press waits. A second press after that leaves the first alone.
    unsigned swaps{},early{};
    for(auto ti:timings())for(unsigned x=330;x<720;x+=19)for(const unsigned gap:{40u,70u,100u,140u}) {
        const unsigned half=gap/2;
        if(!polled(ti,x,x+half) || !polled(ti,x+half,x+gap) || !polled(ti,x+gap,x+gap+half))continue;
        const auto with=tapped(ti,{{x,x+half,X},{x+gap,x+gap+half,X}}),one=tapped(ti,{{x,x+half,X}},false);
        check(!with.flips.empty() && !one.flips.empty(),"a second press costs no flip");
        check(with.flips[0]==one.flips[0],"the first flip starts when it would alone");
        const bool swapped=with.started==std::vector<int>{10};
        check(swapped || with.started==std::vector<int>{4} || with.started==std::vector<int>{4,10},
            "a second press gives its flip once or leaves the first alone");
        if(x+gap+ti.poll<one.flips[0]) {++early;check(swapped,"two presses before the takeoff give the second flip");}
        swaps+=swapped;
    }
    check(early>20 && swaps>early,"a second press also counts while the game has not taken the first");
}
// The jump can refuse the second flip. The first one must be left as it is.
inline void double_tap_late_cases() {
    for(auto ti:timings())for(const unsigned flight:{6u,8u,10u,14u})for(unsigned x=560;x<700;x+=19) {
        const auto with=tapped(ti,{{x,x+25,X},{x+70,x+95,X}},true,flight),one=tapped(ti,{{x,x+25,X}},false,flight);
        check(one.started.empty() || !with.started.empty(),"a second press never costs the first flip");
        check(with.started.empty() || one.flips.empty() || with.flips[0]==one.flips[0],"a short jump still flips at once");
    }
}
// AC475: a Varial Kickflip and a second X 0.08 s later. The jump had taken the first
// flip, so the second was sent as a flick in the air instead. The game made an
// Impossible of it that could not land, 3 of 6.
inline void double_tap_taken_cases() {
    unsigned taken{},later{};
    for(auto ti:timings())for(unsigned x=430;x<700;x+=19)for(const unsigned gap:{50u,80u,110u,140u}) {
        World w;w.time=ti;w.flight=30;w.hides_flip=true;w.tune=double_tap_rules;
        w.pad=[=](unsigned n){return pads({{200,320,A},{x,x+gap/2,X},{x+gap,x+gap+40,X}},n);};
        if(!polled(ti,x,x+gap/2) || !polled(ti,x+gap/2,x+gap) || !polled(ti,x+gap,x+gap+40))continue;
        w.run(64);
        check(w.started.size()==1,"two quick presses turn the board once");
        taken+=w.started==std::vector<int>{4};
        World again;again.time=ti;again.flight=40;again.hides_flip=true;again.tune=double_tap_rules;
        again.pad=[=](unsigned n){return pads({{200,320,A},{x,x+40,X},{x+230,x+270,X}},n);};
        again.run(64);
        const bool twice=again.started==std::vector<int>{4,4};
        later+=twice;
        check(again.started==std::vector<int>{4} || (twice && again.flips[1]>=again.flips[0]+240),
            "a flip of its own waits until the board is done with the first");
    }
    check(taken>20,"the first of them, once the jump has taken it");
    std::cout<<"double tap after the takeoff: first flip kept "<<taken<<", later flips "<<later<<'\n';
}
inline void double_tap_order_cases() {
    for(auto ti:timings()) {
        World w;w.time=ti;w.tune=double_tap_rules;
        w.pad=[](unsigned n){return pads({{200,320,A},{600,640,X},{680,900,B}},n);};
        w.run(56);
        check(w.started==std::vector<int>{4},"a grab right behind the flip does not cost the flip");
        const auto slow=tapped(ti,{{560,600,X},{560+190,790,X}});
        check(std::ranges::find(slow.started,10)==slow.started.end(),"a press after the time is a flip of its own");
        const auto three=tapped(ti,{{560,585,X},{610,635,X},{660,685,X}});
        check(three.started==std::vector<int>{10} || three.started==std::vector<int>{4},
            "three quick taps give one flip, the first if the jump had taken it already");
    }
}
inline void finger_rules(cp::Definition& d) {
    auto rule=move_rule("bs_fingerflip",{{input::ControlSource::buttons,14,input::ControlEdge::press}},300);
    rule.pattern.required_tags=1;rule.pattern.forbidden_tags=0;rule.modifier=13;
    for(auto& other:d.rules)++other.pattern.priority;
    d.rules.push_back(rule);
}
inline void fingerflip_cases() {
    namespace grabs=skater_actions::grabs;
    for(auto ti:timings())for(const bool caught:{true,false}) {
        MoveRun r(ti);
        grabs::finger_requests=grabs::finger_reads=0;grabs::finger_caught=caught;
        r.world.flight=40;
        r.world.tune=finger_rules;
        r.world.pad=[](unsigned n){return pads({{200,320,A},{620,1500,B},{900,980,X}},n);};
        r.world.run(60);
        check(grabs::finger_requests==1 && grabs::finger_flip==4 && r.world.flips.empty(),"X under a held grab asks for one fingerflip and no flip");
        check(!grabs::finger_waits,"with the stick already at rest it starts at once: the game takes none under 0.25 s from the landing");
        expect("fingerflip",r.told(),"bs_fingerflip preparing, bs_fingerflip entered",tag(ti,0));
    }
    grabs::finger_caught=true;
    // AC330: the board flipped three times of three on a flat Ollie and landed
    // under the feet, with no air left for the hand to take it again. It counted
    // as an Ollie. One the game never starts is still no flip.
    for(auto ti:timings())for(const bool starts:{true,false})for(unsigned let_go:{1000u,1500u,2200u}) {
        MoveRun r(ti);
        grabs::finger_requests=grabs::finger_reads=0;grabs::finger_starts=starts;grabs::finger_length=2000;
        r.world.flight=22;
        r.world.tune=finger_rules;
        r.world.pad=[let_go](unsigned n){return pads({{200,320,A},{620,let_go,B},{700,760,X},{2600,2720,A}},n);};
        r.world.run(110);
        check(grabs::finger_requests==1,"the late fingerflip is asked for once");
        expect("fingerflip without a catch",r.told(),starts?"bs_fingerflip preparing, bs_fingerflip entered":"bs_fingerflip preparing, bs_fingerflip refused",tag(ti,let_go));
        check(r.world.jumps.size()==2,"and the next press jumps as always");
    }
    grabs::finger_starts=true;grabs::finger_length=12;
}
inline void game_turns(World& w,unsigned row,const input::PadOutput& out) {
    using namespace plant_fixture;
    if(w.at(row).state!=201) {turned=speed=0;assist=false;turning=turned_once=asked=falling=false;hands=flown=0;return;}
    ++flown;
    falling=flown>w.flight/2;
    hands=out.left_trigger>30 || out.right_trigger>30?hands+1:0;
    asked=std::abs(static_cast<int>(out.left_y))>=far_enough;
    if(!turned_once && asked && hands>=2 && w.flight>least_air) {
        turning=turned_once=true;speed=250;back=out.left_y<0;rolled=std::abs(static_cast<int>(out.left_x))>=8192;
    }
    if(!turning)return;
    // As the Deck recorded it: the stick held is faster, let go it stays as it is,
    // and near the landing the game ends it level if less than half a turn is left.
    const float steps_left=static_cast<float>(w.flight-std::min(flown,w.flight))+1;
    assist=steps_left<12; // Steps are 33 ms.
    speed=std::clamp(speed+static_cast<float>(back?-out.left_y:out.left_y)*30/32767,0.f,720.f);
    const float remaining=360-turned;
    if(assist && remaining>0 && remaining<180)speed=std::min(720.f,remaining/(steps_left*.0333f));
    turned+=speed*.0333f;
    landed_at=turned;
    if(!hands)hands_off=true;
    if(!hands && !(falling && std::cos((facing+(back?-turned:turned))*3.14159265f/180)>-.25f))fell=true;
}
inline void turn_rules(cp::Definition& d) {
    const auto dir=[](unsigned code,input::ControlEdge edge) {return input::ControlToken{input::ControlSource::direction,static_cast<std::uint8_t>(code),edge};};
    for(auto& other:d.rules)other.pattern.priority=static_cast<std::uint16_t>(other.pattern.priority+1);
    for(const auto& [code,name]:{std::pair{8u,"front_flip"},{2u,"back_flip"},{6u,"frontside_roll"}}) {
        auto rule=move_rule(name,{dir(code,input::ControlEdge::press),dir(code,input::ControlEdge::release),dir(code,input::ControlEdge::press)},400);
        rule.pattern.required_tags=1;rule.pattern.forbidden_tags=0;rule.modifier=13;
        d.rules.push_back(rule);
    }
}
constexpr unsigned Right=0x8;
struct TurnRun : MoveRun {
    unsigned pushed{},left_over{},least{24};
    int highest{},lowest{},sideways{},needs{20000};
    bool board{true},signs{true},turned{},rolled{},grabbing{};
    TurnRun(Timing timing,std::vector<Hold> holds,unsigned flight=80) : MoveRun(timing) {
        world.flight=flight;world.tune=turn_rules;
        holds.push_back({200,320,A});
        world.pad=[holds](unsigned n){return pads(holds,n);};
    }
    void go(unsigned steps=100) {
        plant_fixture::far_enough=needs;plant_fixture::least_air=least;
        plant_fixture::board_read=board;plant_fixture::signs_read=signs;
        world.moves=[this](World& w,unsigned row,const input::PadOutput& out) {
            game_turns(w,row,out);
            turned=turned || plant_fixture::turning;rolled=rolled || (plant_fixture::turning && plant_fixture::rolled);
            grabbing=grabbing || plant_fixture::hands>8;
        };
        world.run(steps);
        for(const auto& [k,out]:world.sent) {
            if(out.left_y)++pushed;
            highest=std::max(highest,static_cast<int>(out.left_y));lowest=std::min(lowest,static_cast<int>(out.left_y));
            sideways=std::max(sideways,std::abs(static_cast<int>(out.left_x)));
        }
        left_over=std::prev(world.sent.end())->second.left_y!=0;
    }
};
inline void body_flip_cases() {
    for(auto ti:timings())for(unsigned at=0;at<66;at+=11) {
        const auto taps=[at](unsigned key,unsigned end)->std::vector<Hold> {
            return {{620,end,B},{760+at,820+at,key},{880+at,940+at,key}};
        };
        {
            TurnRun r(ti,taps(Up,1900));r.go();
            expect("B held, Up, Up is a front flip",r.told(),"front_flip preparing, front_flip entered, front_flip ended",tag(ti,at));
            check(r.highest==32767 && !r.sideways && !r.left_over && !plant_fixture::fell,"the stick goes up, and comes back");
            check(std::abs(plant_fixture::landed_at-360)<35,"and the flip is once round at the landing");
        }
        {
            TurnRun r(ti,taps(Down,1900));r.go();
            expect("B held, Down, Down is a back flip",r.told(),"back_flip preparing, back_flip entered, back_flip ended",tag(ti,at));
            check(r.lowest==-32767 && !plant_fixture::fell,"the stick goes down");
            check(std::abs(plant_fixture::landed_at-360)<35,"and the back flip is once round as well");
        }
        // However far the game wants the stick, and off to a side as well.
        for(const int needs:{20000,24000,27000,30000}) {
            TurnRun r(ti,taps(Right,1900));r.needs=needs;r.go();
            expect("B held, Right, Right is a roll",r.told(),"frontside_roll preparing, frontside_roll entered, frontside_roll ended",tag(ti,at)+" "+std::to_string(needs));
            check(r.rolled && !plant_fixture::fell,"with the stick off to a side as it starts");
        }
        {
            TurnRun r(ti,{{620,1900,B},{760+at,820+at,Up}});r.go();
            check(r.phases.empty() && !r.pushed,"one tap is no flip");
        }
        {
            TurnRun r(ti,{{760+at,820+at,Up},{880+at,940+at,Up}});r.go();
            check(r.phases.empty() && !r.pushed,"and nothing turns over without a grab");
        }
    }
}
// Steps of one flight recorded on the Deck on 2026-12-17: a stick flicked in the
// air shows as asked for one step and then not, and without a hand nothing turns.
inline void body_flip_recorded_cases() {
    struct Step {std::array<std::uint32_t,3> words;bool asked;};
    constexpr std::array<Step,8> flight{{
        {{0x0d006020,0x1c080040,0x24000780},false},{{0x4d006020,0x1c080040,0x24000780},true},
        {{0x0d006020,0x1c080040,0x24000780},false},{{0x8b004020,0x08000040,0x24000600},true},
        {{0x8b004020,0x00000040,0x24000600},true},{{0x0b004020,0x00000040,0x24000600},false},
        {{0x4b004020,0x00000040,0x24000600},true},{{0x0b004020,0x00000044,0x24020600},false}}};
    // AC325: the first is with the stick held, the second as the game lines up the landing.
    check(!dingosdk::moves::read_body(std::array<std::uint32_t,3>{0,0x19,0x100000}).assist &&
        dingosdk::moves::read_body(std::array<std::uint32_t,3>{0,0x1c,0x100000}).assist,"the game lining up the landing is read");
    dingosdk::moves::BodyFlipInput flip;
    std::uint64_t now=1000;
    const auto& move=*dingosdk::moves::find("back_flip");
    check(flip.start(move,false,now,dingosdk::moves::read_body(flight[0].words)),"a flight without a flip can have one");
    for(const auto& step:flight) {
        const auto seen=dingosdk::moves::read_body(step.words);
        check(seen.valid && seen.asked==step.asked && !seen.hands && !seen.turning,"the recorded words read as what happened");
        (void)flip.poll(now+=33,true,true,seen);
        check(flip.phase()==MovePhase::preparing,"a stick the game saw is not yet a flip");
    }
}
// Hands off the board in the middle of a turn is a fall in this game. B can be
// let go at any moment and the hands stay on until it is safe.
inline void body_flip_let_go_cases() {
    for(auto ti:timings())for(unsigned end=900;end<2500;end+=37) {
        TurnRun r(ti,{{620,end,B},{760,820,Up},{880,940,Up}});r.go();
        check(!plant_fixture::fell,"letting go of B never drops the skater out of a flip");
        const auto told=r.told();
        check(told.empty() || told=="front_flip preparing, front_flip refused" ||
            told=="front_flip preparing, front_flip entered, front_flip ended","and the answer is what the game did");
        check((told.find("entered")!=std::string::npos)==r.turned,"a turn that happened is always reported, and no other");
        check(std::prev(r.world.sent.end())->second==input::PadOutput{},"the pad is the player's again");
    }
}
// The Deck script held B until just before the landing, and the grab stayed on
// with it. Round and falling, the hands come off for the landing by themselves.
inline void body_flip_landing_cases() {
    for(auto ti:timings())for(const unsigned key:{Up,Down})for(unsigned flight=60;flight<90;flight+=7) {
        TurnRun r(ti,{{620,6000,B},{760,820,key},{880,940,key}},flight);
        unsigned touching{};
        const auto watch=[&] {if(plant_fixture::flown+1>=flight && plant_fixture::flown<=flight)touching=std::max(touching,plant_fixture::hands);};
        r.world.polled=[&](unsigned) {watch();};
        r.go(130);
        check(r.turned && !plant_fixture::fell && plant_fixture::hands_off && !touching,"B still held: the hands are off the board before it lands");
        check(std::abs(plant_fixture::landed_at-360)<35,"once round at the landing, for any height of jump");
    }
}
inline void body_flip_refusal_cases() {
    const std::vector<Hold> taps{{620,1900,B},{760,820,Up},{880,940,Up}};
    const auto refused=[](TurnRun& r,const char* what,Timing ti,unsigned longest) {
        expect(what,r.told(),"front_flip preparing, front_flip refused",tag(ti,0));
        check(!r.left_over && !r.turned && !plant_fixture::fell && r.pushed<=longest,"the stick comes back soon and nothing is claimed");
        check(r.grabbing,"and the grab is still an ordinary grab");
    };
    for(auto ti:timings()) {
        {
            TurnRun r(ti,taps);r.least=500;r.go();
            refused(r,"too little air",ti,80);
        }
        {
            TurnRun r(ti,taps);r.needs=40000;r.go();
            refused(r,"a stick the game does not take",ti,80);
        }
        {
            TurnRun r(ti,taps);r.signs=false;r.go();
            check(r.phases.empty() && !r.pushed && !plant_fixture::fell,"without the game's own signs nothing starts");
        }
        {
            TurnRun r(ti,taps);r.board=false;r.go();
            expect("an unknown board angle",r.told(),"front_flip preparing, front_flip entered, front_flip ended",tag(ti,0));
            check(!plant_fixture::fell && !r.left_over,"the hands then stay on until the landing");
        }
        for(unsigned flight=10;flight<40;++flight) { // Landing at every moment of it.
            TurnRun r(ti,taps,flight);r.least=0;r.go();
            const auto told=r.told();
            check(told.empty() || told.ends_with("refused") || told.ends_with("ended"),"a landing ends it");
            check(!r.left_over && std::prev(r.world.sent.end())->second==input::PadOutput{},"and nothing stays held");
        }
        for(unsigned late=0;late<400;late+=33) { // The second tap comes late.
            TurnRun r(ti,{{620,1900,B},{760,820,Up},{900+late,960+late,Up}});r.go();
            const auto told=r.told();
            check(told.empty() || told=="front_flip preparing, front_flip entered, front_flip ended","a late second tap is a flip or nothing");
            check((told.empty() || r.turned) && !plant_fixture::fell && !r.left_over,"and leaves nothing behind");
        }
        {
            TurnRun r(ti,{{620,3000,B},{760,820,Up},{880,940,Up},{1900,1960,Up},{2020,2080,Up}},130);r.go(150);
            expect("a second flip in one jump",r.told(),"front_flip preparing, front_flip entered, front_flip ended",tag(ti,0));
            check(!r.left_over,"the game turns over once a flight, so the second is not asked for");
        }
        {
            TurnRun r(ti,{{620,1900,B},{760,820,Up},{880,940,Up},{3700,3820,A}},50);r.world.flight=50;r.go(150);
            check(r.world.jumps.size()==2,"the next press jumps as always");
        }
    }
}
inline void move_call_cases() {
    for(auto ti:timings()) {
        MoveRun r(ti);
        std::vector<std::string> answers;
        r.world.pad=[](unsigned n){return pads({{400,520,0x100}},n);};
        r.world.polled=[&](unsigned now) {
            const auto press=cp::press("survey",8,0,false,now);
            if(!press || !press->sequence || !answers.empty())return;
            const auto ask=[&](std::uint64_t sequence,std::uint64_t until,const char* owner="survey") {
                return cp::request_move(owner,{dingosdk::moves::Id::beanplant,8,sequence,until},now);
            };
            check(!ask(press->sequence,now+100,"someone else").empty() && !ask(press->sequence+1,now+100).empty() &&
                !ask(press->sequence,now).empty(),"another plugin, press or an old one is refused");
            answers.push_back(ask(press->sequence,now+100));
            check(!ask(press->sequence,now+100).empty(),"the same press starts one move only");
            const auto taken=cp::press("survey",8,0,false,now);
            check(taken && taken->claimed,"the press belongs to the move");
        };
        r.world.run(60);
        check(answers.size()==1 && answers[0].empty(),"a judged press starts the game's own move");
        check(plant_fixture::releases==1,"and it ran to its end");
    }
}
inline void move_definition_cases() {
    fixture::reset_frame();
    const auto why=[](auto change) {
        auto d=arcade();plant_rules(d);change(d);
        const auto text=cp::configure("survey",d,100);
        cp::cancel_all();return text;
    };
    check(why([](cp::Definition&){}).empty(),"the plants, the slide and the arcade rules live together");
    check(!why([](cp::Definition& d){d.rules.back().move=dingosdk::moves::Id::none;}).empty(),"a move needs a name");
    check(!why([](cp::Definition& d){d.rules.back().pattern.required_tags=1;}).empty(),"a plant needs the ground");
    check(!why([](cp::Definition& d){d.rules.front().move=dingosdk::moves::Id::boneless;}).empty(),"only a move rule names one");
    check(!why([](cp::Definition& d){double_tap_rules(d);d.press_wait.reset();}).empty(),"a second press needs waiting presses");
    check(!why([](cp::Definition& d){double_tap_rules(d);for(auto& r:d.rules)if(r.upgrade)r.upgrade=cp::Action::grab;}).empty(),"and a flip");
}
inline void move_cases() {
    catalog();
    for(const auto id:{4,10})fixture::catalog->prepared.emplace_back(static_cast<std::uint8_t>(id),false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,-32767},{18,24000,0},{21,0,0},{53,0,0}});
    move_definition_cases();
    plant_cases();
    unread_plant_cases();
    plant_refusal_cases();
    unanswered_cases();
    pushed_plant_cases();
    push_then_plant_cases();
    held_push_then_plant_cases();
    push_then_boneless_cases();
    late_plant_cases();
    slide_cases();
    double_tap_catalog();
    single_tap_cases();
    double_tap_cases();
    double_tap_late_cases();
    double_tap_taken_cases();
    double_tap_order_cases();
    fingerflip_cases();
    body_flip_cases();
    body_flip_recorded_cases();
    body_flip_let_go_cases();
    body_flip_landing_cases();
    flip_turns::cases();
    body_flip_refusal_cases();
    move_call_cases();
}
}
