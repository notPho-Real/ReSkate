#pragma once
#include "Engine/Core/Platform/play_clock.h"
#include "Engine/Game/Build/20260929/crouch_observation.h"
// Closed-loop game stand-in. Phases, contacts, modes and flip ids are the ones
// recorded from it on a Steam Deck.
namespace survey {
using namespace dingosdk;
namespace cp=control_program;
namespace g=skater_actions::grabs;
struct Phase {
    unsigned state=100,mode=1,trucks=0xc000;
    int flip=-1;
    bool push=false,fakie=false,feet=false;
};
inline bool air(unsigned s) {
    return s==200||s==201;
}
struct Timing {
    unsigned poll=30,offset=0,state_lead=0,mode_lead=0,truck_lead=0,tick=16;
    unsigned take=0;
};
inline cp::Definition arcade() {
    cp::Definition d;
    d.controller=0;
    d.walk_controls=true;
    d.stick_push=true;
    d.capture_buttons=0xf38f;
    d.capture_triggers=3;
    d.capture_axes=12;
    d.gates={13057,12800,12800,13057,31};
    d.control_order={13,14,15,12,8,16,6,9,17,7};
    d.direction_order={8,2,4,6,7,9,1,3};
    d.axis_projection=input::AxisProjection{12800,13057,3,2,false};
    d.balance=skater_control::BalancePolicy{1500,1500,500,0xf030,0x9030,3,0};
    d.rail_entry=cp::RailEntryPolicy{15,0x37030,true};
    d.press_wait=cp::PressWaitPolicy{250,300,250,false,true,650};
    d.balance->flight_ms=60000;
    d.balance->level_ms=400;
    const auto rule=[&](cp::Action a,unsigned tags,unsigned pri,unsigned ms,unsigned code) {
        cp::Rule r;
        r.action=a;
        r.pattern.required_tags=tags;
        r.pattern.priority=static_cast<std::uint16_t>(pri);
        r.pattern.window_ms=ms;
        r.pattern.count=1;
        r.pattern.steps[0]={input::ControlSource::buttons,static_cast<std::int16_t>(code),input::ControlEdge::press};
        return r;
    };
    auto a=rule(cp::Action::select_held,2,1,150,12);
    a.decision_controls=0x10000;
    d.rules.push_back(a);
    d.rules.push_back(rule(cp::Action::ollie,4,1,500,12));
    for(unsigned tags:{1u,2u,4u}) {
        auto x=rule(cp::Action::kickflip,tags,0,300,14);
        x.direction=std::int16_t{0};
        x.repeat_limit=3;
        x.repeat_ms=300;
        x.cancel_controls=0x3b030;
        x.after_release=tags!=1;
        if(tags==2)x.pattern.forbidden_tags=8;
        d.rules.push_back(x);
        auto b=rule(cp::Action::grab,tags,3,300,13);
        b.direction=std::int16_t{0};
        b.grab="basic_bs_grab";
        b.cancel_controls=0x39030;
        b.after_release=tags!=1;
        if(tags==2)b.pattern.forbidden_tags=8;
        d.rules.push_back(b);
    }
    for(unsigned tags:{2u,1u})for(bool nose:{false,true}) {
        cp::Rule m;
        m.action=nose?cp::Action::balance_front:cp::Action::balance_rear;
        m.pattern.required_tags=tags;
        m.pattern.priority=5;
        m.pattern.window_ms=450;
        m.pattern.count=2;
        m.pattern.opposed_axis=m.pattern.inclusive_boundary=true;
        const std::int16_t up=8,down=2;
        m.pattern.steps={input::ControlToken{input::ControlSource::direction,nose?down:up,input::ControlEdge::press}, input::ControlToken{input::ControlSource::direction,nose?up:down,input::ControlEdge::press}};
        d.rules.push_back(m);
    }
    return d;
}
struct World {
    static constexpr unsigned period=33;
    std::vector<Phase> script; // What the ground does without input.
    std::map<unsigned,Phase> jumped; // Phases a jump put over it.
    std::vector<Phase> landing{{100,1,0xc000}}; // First steps on the ground after a jump.
    unsigned stance_at=0; // Step from which the stance bit is the other way round.
    unsigned flight=22; // Steps in 201 after a jump.
    Timing time;
    std::set<unsigned> stalls; // Steps followed by a hitch of the input thread.
    unsigned stall_ms=0;
    std::set<unsigned> freezes;
    unsigned freeze_ms=0; // The whole game stops after these steps.
    // What comes first when it goes on: reads of the pad, the next step, or reads
    // all along, when only physics had stopped.
    enum class Thaw { reads, step, never_deaf };
    Thaw thaw=Thaw::reads;
    bool pad_waits=false; // The player's thumbs stop with the game.
    bool waits=true; // The DLL's clock waits with the game, as it has since the freeze of AC352.
    std::set<unsigned> breaks; // A grab the script releases by step, for G4.
    std::function<input::PadOutput(unsigned)> pad;
    std::function<void(cp::Definition&)> tune; // More rules than arcade() has.
    std::function<void(World&,unsigned,const input::PadOutput&)> moves; // What else the game does with a step's pad.
    std::function<void(unsigned)> polled; // After each read, for what a plugin would ask then.
    std::vector<int> ids; // The flips asked for.
    std::vector<int> started; // The flips the board did.
    // Results
    std::vector<unsigned> jumps,flips,catches;
    std::vector<std::string> grabbed; // The grab asked for at each catch.
    unsigned drags=0,manuals=0,sessions=1;
    std::string stopped;
    unsigned runout=3; // Steps after a rail in which the game still pops.
    std::vector<int> intent; // rail permission at each published step.
    struct Seen {
        unsigned at;
        bool stamped,claimed;
    };
    std::map<unsigned,std::vector<Seen>> journal; // Every original press afterwards.
    unsigned steps_done=0;
    bool deaf=false; // The jump's launch accepts a flip and ends without taking it.
    bool heard=false; // The game writes that flip down first. AC325 lost two Kickflips that way.
    // Steps from the takeoff to the end of the launch, 0 for a launch without one.
    // On the Deck it ends about 110 ms after the takeoff, unless it is retained.
    unsigned launch_steps=0;
    // The game ends this launch itself at that step, held or not, and shows trick 0
    // for the one step. AC329 pack1 and pack5, and flips before them.
    unsigned launch_drops=0;
    // A flip its launch took shows as the jump, 1 or 0, for about 0.25 s and then as
    // none, never as itself. That launch is used up. AC475, 13 of 13 flips.
    bool hides_flip=false;
    unsigned took_off=0; // When the first jump left the ground.
    // Steps published after the packet before them was read and before it was
    // delivered. Those two take separate locks, so a step can fall between.
    std::set<unsigned> between;
    bool every_between=false;
    unsigned fell_between=0;
    std::map<unsigned,input::PadOutput> sent; // What each poll gave the game.
    bool drives=false;
    unsigned push_feet=0; // For how many steps the game says that a push has the feet.
    unsigned push_lag=0,pushed_at=0; // Stick pushes, and how long the game takes to start one.
    std::map<unsigned,bool> balanced; // A Manual held by the board at each step.
    bool held_manual() const {
        for(const auto& [step,held]:balanced)if(held)return true;
        return false;
    }
    Phase at(unsigned k) const {
        const auto f=jumped.find(k);
        if(f!=jumped.end())return f->second;
        return k<script.size()?script[k]:Phase{};
    }
    void run(unsigned total) {
        fixture::reset_frame();
        cp::cancel_all();
        PlayClock play;
        const auto clock=[&](unsigned real) {
            return waits?static_cast<unsigned>(play.at(real)):real;
        };
        unsigned frozen=0;
        fixture::rider={1,2,3,4,5};
        fixture::native_ready=fixture::gesture_permitted=fixture::request_allowed=fixture::catalog_ready=true;
        g::ready=true;
        g::holding=g::withdrawing=false;
        fixture::diagnostic_active=true;
        fixture::launch_until=0;
        fixture::actor_trick.reset();
        const auto requests0=fixture::requests,grabs0=g::requests;
        unsigned seen_flips=requests0,seen_grabs=grabs0;
        skater_control::State native;
        int crouch=0;
        unsigned lean=0;
        bool leaned=false;
        unsigned flip_at=0;
        unsigned taken_at=0;
        bool flip_live=false,flick=false,launch_over=false;
        std::uint64_t flicked=0;
        unsigned leave=0;
        const auto sample=[&](const Phase& p) {
            skater_control::Sample v{true,p.state,p.mode};
            v.words[1]=p.trucks;
            v.words[0]=(p.push?0x40u:0u)|(p.fakie?0x20u:0u)|(p.feet?0x10u:0u);
            return v;
        };
        const auto shown=[&](unsigned k) {
            auto p=at(k);
            p.fakie=stance_at && k>=stance_at;
            p.feet=push_feet && pushed_at && k>=pushed_at && k<pushed_at+push_feet;
            if(hides_flip && !flick && taken_at && air(p.state))p.flip=k<taken_at+8?1:-1;
            else if(flip_live && air(p.state) && k>=flip_at+2 && k<flip_at+10)p.flip=2;
            else if(launch_drops && leave && air(p.state) && k>=leave+launch_drops)p.flip=k==leave+launch_drops?0:-1;
            return p;
        };
        unsigned when=1000,due=1000+period;
        const auto publish=[&](unsigned k,bool first) {
            play.step(when);
            const auto now=clock(when);
            const auto p=shown(k);
            if(flip_live) {
                if(!flick && k==flip_at+1) {
                    (void)fixture::delivery.intent(fixture::next_ticket,now);
                    (void)fixture::delivery.commit(fixture::next_ticket,now);
                    started.push_back(fixture::selection);
                    if(hides_flip) {taken_at=k;launch_over=true;}
                }
                if(!flick && k==flip_at+2) {
                    (void)fixture::delivery.initialize(fixture::next_ticket,now);
                    fixture::gesture_permitted=true;
                }
                if(k>=flip_at+10 || !air(p.state)) {
                    flip_live=flick=false;
                    fixture::gesture_permitted=true;
                }
            }
            const auto before=fixture::observed;
            fixture::observed=native.observe(now,{1,2,3,4,5},sample(p),{true,p.flip,6},false,.033f);
            if(p.state==200 || (p.state==201 && !air(before.state))) {
                if(!air(before.state)) {launch_over=false;taken_at=0;}
                leave=k;
            }
            fixture::actor_trick=air(p.state)?std::optional<int>(p.flip==-1?1:p.flip):std::nullopt;
            if(air(p.state) && !took_off)took_off=now-1000;
            // The board must still be rising, or its launch be held a little past the top.
            const bool held=now<fixture::launch_until && fixture::launch_slowest<0;
            fixture::request_allowed=air(p.state) && k<leave+flight/2+(held?2u:0u);
            if(!first) {
                dingosdk::control_observer::Observation step{fixture::rider,{},{},fixture::observed,now,.033f,false};
                if(push_feet) {
                    namespace native=dingosdk::game::build::v20260929::control_observation;
                    step.sample=sample(p);
                    step.sample.words[native::crouch_taken_word]|=native::crouch_taken; // This skater always crouches when asked.
                }
                fixture::listener(step);
            }
            // A launch that has ended never opens again in the same jump.
            if(launch_steps && air(p.state) && k>=leave+launch_steps && (now>=fixture::launch_until || !fixture::request_allowed))launch_over=true;
            if(launch_drops && air(p.state) && k>=leave+launch_drops)launch_over=true;
        };
        publish(0,true);
        fixture::diagnostic_clock=1000;
        fixture::diagnostic_sample=sample(at(0));
        auto def=arcade();
        if(tune)tune(def);
        const auto why=cp::configure("survey",def,1000);
        if(!why.empty()) {
            std::cerr<<why<<'\n';
            std::exit(2);
        }
        unsigned row=0;
        input::PadOutput out{};
        unsigned hold_until=0,taken=0;
        for(unsigned now=1001;now<=1000+period*total;++now) {
            if(now==due) {
                ++row;
                when=now;
                publish(row,false);
                due=now+period;
                if(freezes.contains(row)) {
                    due+=freeze_ms;
                    hold_until=thaw==Thaw::never_deaf?0:thaw==Thaw::step?due:now+freeze_ms;
                    if(pad_waits)frozen+=freeze_ms;
                }
                steps_done=row;
                taken=now+time.take;
                if(stalls.contains(row))hold_until=now+stall_ms;
                if(const auto s=cp::rail_entry(fixture::rider,clock(now));true)intent.push_back(static_cast<int>(s.decision));
            }
            if(now==taken) {
                // The game takes its stick once a step.
                const auto p=at(row);
                if(moves)moves(*this,row,out);
                unsigned out_for=0;
                while(at(row-out_for).state==701 && out_for<row)++out_for;
                const bool rail=(p.state>=400 && p.state<500) || (p.state==701 && p.mode==1 && out_for<=runout),lifted=p.state==100 && !p.push && (p.trucks==0x4000 || p.trucks==0x8000) && leaned,ground=(p.state==100 && p.trucks==0xc000 && !p.push) || (lifted && crouch) || (lifted && out.right_y<=-30000);
                // A full crouch in a Manual drags the tail and brakes.
                if(lifted && out.right_y<=-30000)++drags;
                if((ground || rail) && out.right_y<=-20000)++crouch;
                else if((ground || rail) && out.right_y>=20000 && crouch>=(rail?1:2)) {
                    jumps.push_back(now-1000);
                    crouch=0;
                    unsigned k=row+1;
                    const auto put=[&](Phase q) {
                        jumped[k++]=q;
                    };
                    if(rail) {
                        put({701,1,0});
                        put({701,0,0,31});
                        put({200,0,0,31});
                        put({200,2,0,31});
                    } else {
                        put({103,0,0xc000,1});
                        put({103,0,0x4000,1});
                        put({103,0,0x4000,1});
                        put({200,0,0,1});
                    }
                    for(unsigned i=0;i<flight;++i)put({201,2,0,i<4?(rail?31:1):-1});
                    for(const auto& q:landing)put(q);
                    while(k<total+5)put({});
                }
                else if(out.right_y>-20000 && out.right_y<20000)crouch=0;
                if(const auto b=cp::status("survey");b && b->balance.input_sequence) {
                    // The game lifts a truck once it is told to balance.
                    if(p.state==100 && p.mode==1 && at(row-1).trucks==0xc000 && p.trucks==0xc000 && std::abs(static_cast<int>(out.right_y))>2000 && b->balance.direction && !b->balance.ended && ++lean>=2) {
                        leaned=true;
                        for(unsigned n=row+1;n<total+5;++n) {
                            auto q=at(n);
                            if(q.state!=100 || q.trucks!=0xc000)break;
                            q.trucks=b->balance.direction<0?0x4000:0x8000;
                            jumped[n]=q;
                        }
                    }
                }
            }
            if(now<hold_until)continue;
            const auto live=[&](unsigned lead) {
                return shown(now+lead>=due?row+1:row);
            };
            const auto read_at=clock(now);
            fixture::diagnostic_clock=read_at;
            fixture::diagnostic_sample=sample({live(time.state_lead).state,live(time.mode_lead).mode,live(time.truck_lead).trucks,-1,live(time.state_lead).push,live(time.state_lead).fakie,live(time.state_lead).feet});
            if((now+time.offset)%time.tick==0) {
                cp::tick(read_at,true);
                if(const auto b=cp::status("survey");b && b->balance.input_sequence && !b->balance.ended)(void)cp::hold("survey",cp::Hold::balance,true,read_at,b->balance.input_sequence);
                if(const auto s=cp::status("survey");!s) {
                    if(stopped.empty())stopped=std::to_string(now-1000);
                    (void)cp::configure("survey",def,read_at);
                    ++sessions;
                }
                else if(s->decision_dependency) (void)cp::decide("survey",{s->gesture.press_sequence,s->gesture.release_sequence,s->decision_dependency,0,cp::Action::ollie},read_at);
            }
            if((now+time.offset)%time.poll)continue;
            // Thumbs that wait stand still with the game.
            const unsigned thumbs=(pad_waits && freezes.contains(row)?std::max(now,when+freeze_ms):now)-1000-frozen;
            auto p=pad(thumbs);
            std::string gone;
            const auto s0=cp::status("survey");
            const auto m0=s0?s0->balance.input_sequence:0;
            cp::observe(0,p,read_at,true);
            // The plugin asks for a push while the stick is up on the ground.
            if(p.left_y>=13000 && drives)(void)cp::hold("survey",cp::Hold::push,true,read_at);
            if((every_between || between.contains(row+1)) && due-now<=time.poll && !freezes.contains(row+1) && !stalls.contains(row+1)) {
                ++row;
                ++fell_between;
                when=now;
                publish(row,false);
                due+=period;
                steps_done=row;
                taken=now+1+time.take;
                if(const auto s=cp::rail_entry(fixture::rider,clock(now));true)intent.push_back(static_cast<int>(s.decision));
            }
            out=p;
            cp::mask(0,out);
            sent[now-1000]=out;
            if(polled)polled(now);
            if(drives && (out.buttons&0x4000u) && !(p.buttons&0x4000u) && !pushed_at) {
                pushed_at=row+1+push_lag/period;
                for(unsigned k=pushed_at;k<pushed_at+(push_lag>100?9:5);++k) {
                    auto q=at(k);
                    if(q.state==100) {
                        q.push=true;
                        jumped[k]=q;
                    }
                }
            }
            if(fixture::requests!=seen_flips && (deaf || launch_over)) {
                seen_flips=fixture::requests;
                if(heard || launch_over)(void)fixture::delivery.intent(fixture::next_ticket,101);
            }
            if(fixture::requests!=seen_flips) {
                seen_flips=fixture::requests;
                flips.push_back(now-1000);
                ids.push_back(fixture::selection);
                flip_at=row;
                flip_live=true;
                fixture::gesture_permitted=false;
            }
            // The game's own flick in the air. It holds no actor, and turns the board two steps later.
            if(const auto f=cp::status("survey");f && (f->gesture.native_id==2 || f->gesture.native_id==4 || f->gesture.native_id==10) && f->gesture.press_sequence!=flicked) {
                flicked=f->gesture.press_sequence;
                flips.push_back(now-1000);
                flip_at=row+1;
                flip_live=flick=true;
                started.push_back(static_cast<int>(f->gesture.native_id));
            }
            if(g::requests!=seen_grabs) {
                seen_grabs=g::requests;
                catches.push_back(now-1000);
                grabbed.emplace_back(g::selected?g::selected->name:"");
            }
            const auto s1=cp::status("survey");
            if(s1 && s1->balance.input_sequence && s1->balance.input_sequence!=m0)++manuals;
            if(s1 && s1->balance.supported)balanced[row]=true;
        }
        for(unsigned c:{8u,9u,12u,13u,14u,15u,16u,17u})if(const auto r=cp::press("survey",c,0,false,clock(1000+period*total));r && r->sequence)journal[c].push_back({static_cast<unsigned>(r->at-1000),r->origin.valid,r->claimed});
        fixture::diagnostic_active=false;
        fixture::gesture_permitted=fixture::request_allowed=true;
        fixture::actor_trick.reset();
        g::holding=false;
        cp::cancel_all();
    }
};
inline void catalog() {
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    for(const auto context:{skater_actions::NativeGestureContext::ground,skater_actions::NativeGestureContext::from_grind}) fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,context, std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{21,0,0},{53,0,0}});
    fixture::catalog->prepared.emplace_back(std::uint8_t{16},true,skater_actions::NativeGestureContext::ground, std::vector<skater_actions::StickStep>{{0,0,32767},{18,0,-32767},{21,0,0},{53,0,0}});
    fixture::catalog->prepared.emplace_back(std::uint8_t{2},false,skater_actions::NativeGestureContext::ground, std::vector<skater_actions::StickStep>{{0,-24000,-24000},{18,24000,24000},{21,0,0},{53,0,0}});
    fixture::catalog->prepared.back().held_air_steps={{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}};
}
}
