#pragma once
// The game's own moves, asked for by name, and two presses for one flip. The
// stand-in below answers as the game was seen to: a hand or a front foot first,
// then the plant, and only for the right buttons and options.
#include "lost_press_world.h"
namespace plant_fixture {
using namespace dingosdk;
bool loaded=true,left{},right{},can{},no_comply{},boneless{};
unsigned foot{},hand{},slide{};
std::uint16_t last_buttons{};
std::array<bool,3> options{};
bool held{};
float turned{};       // How far the skater has turned over, in degrees.
bool turns_over=true; // Whether this grab does.
bool board_read=true;
std::uint64_t option_lag=30;
unsigned releases{};
void reset() {
    loaded=true;left=right=can=no_comply=boneless=held=false;foot=hand=slide=0;last_buttons=0;options={};option_lag=30;releases=0;
    turned=0;turns_over=board_read=true;
}
}
namespace dingosdk::native_moves {
void tick(std::uintptr_t,bool) noexcept {}
bool available() noexcept {return plant_fixture::loaded;}
moves::PlantObservation observe(const NoBailSkater&,std::uint64_t now,std::uint64_t step) noexcept {
    using namespace plant_fixture;
    moves::PlantObservation seen;
    if(!loaded)return seen;
    seen.valid=true;seen.can_no_comply=can;seen.no_comply=no_comply;seen.boneless=boneless;
    seen.left_hand=left;seen.right_hand=right;seen.grab=left?1:right?2:0;
    seen.state=fixture::diagnostic_sample.state;seen.at=now;seen.step=step;return seen;
}
bool hold_options(const std::array<bool,3>& values,std::uint64_t since,std::uint64_t now) noexcept {
    plant_fixture::options=values;plant_fixture::held=true;
    return now>=since+plant_fixture::option_lag;
}
std::optional<float> board_up(const NoBailSkater&) noexcept {
    if(!plant_fixture::board_read)return std::nullopt;
    return std::cos(plant_fixture::turned*3.14159265f/180);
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
        foot=swapped && (out.buttons&0x1000u)?foot+1:0;
        can=foot>=2 && foot<20;
        if(can && out.right_y<=-20000 && !no_comply) {no_comply=true;leave(3);}
        const bool trigger=(out.left_trigger>30)!=(out.right_trigger>30);
        hand=trigger?hand+1:0;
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
// Whatever stops the move, the press is an Ollie or the pad goes back.
inline void plant_refusal_cases() {
    const auto pad=[](unsigned n){return pads({{200,260,Up},{320,440,A}},n);};
    for(auto ti:timings()) {
        {
            MoveRun r(ti);plant_fixture::loaded=false;r.world.pad=pad;r.world.run(60);
            check(r.phases.empty() && r.world.jumps.size()==1,"without the game's state the press is an Ollie");
        }
        {
            MoveRun r(ti);plant_fixture::option_lag=100000;r.world.pad=pad;r.world.run(120);
            expect("options never read",r.told(),"no_comply preparing, no_comply refused",tag(ti,0));
            check(plant_fixture::releases && !plant_fixture::held,"a move that never starts gives everything back");
            const auto later=std::prev(r.world.sent.end())->second;
            check(later==input::PadOutput{},"and the pad is the player's again");
        }
        {
            MoveRun r(ti);r.world.moves=nullptr;r.world.pad=[](unsigned n){return pads({{200,250,Up},{300,350,Up},{420,500,A},{2000,2120,A}},n);};
            r.world.run(90);
            expect("a hand that never comes",r.told(),"boneless preparing, boneless refused",tag(ti,0));
            check(r.world.jumps.size()==1,"the next press jumps again");
        }
        {
            MoveRun r(ti);r.world.pad=pad; // The ground goes away under it.
            r.world.script.assign(13,Phase{});r.world.script.resize(40,Phase{201,2,0});
            r.world.moves=nullptr;r.world.run(60);
            check(r.told()=="no_comply preparing, no_comply refused" || r.phases.empty(),"riding off a ledge ends it");
        }
    }
}
// A press read in a gap, and one made just before the landing.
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
inline void double_tap_cases() {
    // The jump leaves the ground near 450 to 530 ms.
    for(auto ti:timings())for(unsigned at=0;at<220;at+=11) {
        const auto run=[&](std::vector<Hold> taps) {
            World w;w.time=ti;w.tune=double_tap_rules;
            taps.push_back({200,320,A});
            w.pad=[taps](unsigned n){return pads(taps,n);};
            w.run(56);return w.ids;
        };
        const unsigned x=400+at;
        check(run({{x,x+50,X},{x+100,x+150,X}})==std::vector<int>{10},"two quick taps give the second flip, once");
        check(run({{x,x+50,X}})==std::vector<int>{4},"one tap gives the plain flip");
        check(run({{x,x+200,X}})==std::vector<int>{4},"a held press gives the plain flip");
    }
}
inline void double_tap_order_cases() {
    // A grab right behind the flip must not cost the flip.
    for(auto ti:timings()) {
        World w;w.time=ti;w.tune=double_tap_rules;
        w.pad=[](unsigned n){return pads({{200,320,A},{600,640,X},{680,900,B}},n);};
        w.run(56);
        check(w.ids==std::vector<int>{4},"another button ends the wait for a second tap");
    }
}
inline void fingerflip_cases() {
    namespace grabs=skater_actions::grabs;
    for(auto ti:timings())for(const bool caught:{true,false}) {
        MoveRun r(ti);
        grabs::finger_requests=grabs::finger_reads=0;grabs::finger_caught=caught;
        r.world.flight=40;
        r.world.tune=[](cp::Definition& d) {
            auto rule=move_rule("bs_fingerflip",{{input::ControlSource::buttons,14,input::ControlEdge::press}},300);
            rule.pattern.required_tags=1;rule.pattern.forbidden_tags=0;rule.modifier=13;
            for(auto& other:d.rules)++other.pattern.priority;
            d.rules.push_back(rule);
        };
        r.world.pad=[](unsigned n){return pads({{200,320,A},{620,1500,B},{900,980,X}},n);};
        r.world.run(60);
        check(grabs::finger_requests==1 && grabs::finger_flip==4 && r.world.flips.empty(),"X under a held grab asks for one fingerflip and no flip");
        expect("fingerflip",r.told(),caught?"bs_fingerflip preparing, bs_fingerflip entered":"bs_fingerflip preparing, bs_fingerflip refused",tag(ti,0));
    }
    grabs::finger_caught=true;
}
// The game turns the skater over while a hand has the board and the stick is up
// or down. It levels out by itself once the stick is let go near upright.
inline void game_turns(World& w,unsigned row,const input::PadOutput& out) {
    using namespace plant_fixture;
    if(w.at(row).state!=201) {turned=0;return;}
    const bool pushed=(out.left_trigger || out.right_trigger) && std::abs(static_cast<int>(out.left_y))>20000;
    if(pushed && turns_over)turned+=out.left_y>0?-15.f:15.f;
    else if(std::abs(turned)>270)turned=0;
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
    unsigned pushed{},left_over{};
    int highest{},lowest{},sideways{};
    TurnRun(Timing timing,std::vector<Hold> holds,unsigned flight=80) : MoveRun(timing) {
        world.flight=flight;world.tune=turn_rules;world.moves=game_turns;
        holds.push_back({200,320,A});
        world.pad=[holds](unsigned n){return pads(holds,n);};
    }
    void go() {
        world.run(100);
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
            expect("B held, Up, Up is a front flip",r.told(),"front_flip preparing, front_flip entered",tag(ti,at));
            check(r.highest==32767 && !r.lowest && !r.sideways && !r.left_over,"the stick goes up only, and comes back");
        }
        {
            TurnRun r(ti,taps(Down,1900));r.go();
            expect("B held, Down, Down is a back flip",r.told(),"back_flip preparing, back_flip entered",tag(ti,at));
            check(r.lowest==-32767 && !r.highest,"the stick goes down only");
        }
        {
            TurnRun r(ti,taps(Right,1900));r.go();
            expect("B held, Right, Right is a roll",r.told(),"frontside_roll preparing, frontside_roll entered",tag(ti,at));
            check(r.sideways>20000 && r.lowest<-20000,"with the stick off to a side");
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
inline void body_flip_refusal_cases() {
    const std::vector<Hold> taps{{620,1900,B},{760,820,Up},{880,940,Up}};
    for(auto ti:timings()) {
        {
            TurnRun r(ti,taps);plant_fixture::turns_over=false;r.go();
            expect("a grab that does not turn",r.told(),"front_flip preparing, front_flip refused",tag(ti,0));
            check(!r.left_over,"a flip that never turned is not claimed, and the stick comes back");
        }
        {
            TurnRun r(ti,taps);plant_fixture::board_read=false;r.go();
            check(r.phases.empty() && !r.pushed,"without the board's angle nothing starts");
        }
        {
            TurnRun r(ti,taps,24);r.go();
            expect("the ground came first",r.told(),"front_flip preparing, front_flip refused",tag(ti,0));
            check(!r.left_over,"a landing ends it");
        }
        {
            TurnRun r(ti,{{620,960,B},{760,820,Up},{880,940,Up}});r.go();
            expect("B let go at once",r.told(),"front_flip preparing, front_flip refused",tag(ti,0));
        }
        {
            TurnRun r(ti,{{620,1480,B},{760,820,Up},{880,940,Up}});r.go();
            expect("B let go upside down",r.told(),"front_flip preparing, front_flip entered",tag(ti,0));
        }
        {
            TurnRun r(ti,{{620,3000,B},{760,820,Up},{880,940,Up},{1900,1960,Up},{2020,2080,Up}},130);r.go();
            expect("two flips in one grab",r.told(),"front_flip preparing, front_flip entered, front_flip preparing, front_flip entered",tag(ti,0));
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
    plant_refusal_cases();
    late_plant_cases();
    slide_cases();
    double_tap_cases();
    double_tap_order_cases();
    fingerflip_cases();
    body_flip_cases();
    body_flip_refusal_cases();
    move_call_cases();
}
}
