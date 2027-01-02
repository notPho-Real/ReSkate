#pragma once
// A rail beside the jump, as played on AC455. With the button let go in the air,
// or first pressed after the takeoff, he flew past rails well inside a metre.
// Uses the fixture of control_program_tests.cpp, which includes it before main.
namespace rail_reach_cases {
using namespace dingosdk;
namespace cp=control_program;
using Decision=cp::RailEntryDecision;
constexpr std::uint16_t y=0x8000;
inline void pad(std::uint16_t buttons,std::uint64_t at,std::uint8_t left=0) {
    input::PadOutput out{};out.buttons=buttons;out.left_trigger=left;
    cp::observe(0,out,at,true);
}
inline bool allowed(std::uint64_t at) {
    const auto seen=cp::rail_entry(fixture::rider,at);
    return seen.decision==Decision::allow && seen.sequence;
}
inline bool setup(unsigned tap,bool late) {
    cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
    auto& f=fixture::observed;
    f.flip_id=-1;fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    fixture::motion_available=true;fixture::motion_missing=fixture::motion_state_mismatch=fixture::motion_owner_changed=false;
    fixture::motion_state_override=0;fixture::root_missing=fixture::root_nonfinite=fixture::publication_available=false;
    fixture::motion_position={49.26f,1.08f,-2.3f};fixture::motion_velocity={0,0,7};fixture::delivery={};
    grind_target::test_target=grind_target::Target{true,false,{}};air_writer_calls=air_writer_fault=0;
    auto def=definition();
    def.control_order={13,14,15,12,8,16,6,9,17,7};def.capture_buttons=0xf38f;def.capture_axes=12;
    auto& rule=def.rules.front();rule.action=cp::Action::rail_align;
    rule.pattern.steps[0].code=15;rule.cancel_controls=0x37030;
    def.rail_entry=cp::RailEntryPolicy{15,0x37030,true,tap,late};def.capture_triggers=3;def.observe_motion=true;
    f.airborne=false;f.state=103;f.mode=1;f.contacts=0xc000;f.sampled_at=100;
    const bool ready=cp::configure("reach",def,100).empty();
    check(ready,"rail reach fixture configures");
    pad(0,100);fixture::step(110);pad(0,111);
    return ready;
}
inline void take_off(std::uint64_t at) {
    auto& f=fixture::observed;
    f.airborne=true;f.airborne_started_known=true;f.airborne_started_at=at;++f.airborne_episode;
    f.state=201;f.mode=2;f.contacts=0;++f.action_generation;++f.mode_generation;++f.contact_generation;
    fixture::motion_velocity={0,2,7};
    fixture::step(at);pad(0,at+1);
}
enum class After { nothing,another_button,trigger,caught,landed,next_flight };
inline void tap(unsigned allowance,After after) {
    if(!setup(allowance,false))return;
    take_off(127);
    auto& f=fixture::observed;
    std::uint64_t at=144;
    for(;at<224;at+=16){fixture::step(at);pad(y,at+1);}
    check(allowed(at-14),"held in the air it counts");
    const auto released=at+1;
    fixture::step(at);pad(0,released);at+=16;
    check(allowed(released)==(allowance!=0),"a button just let go counts only where that was asked for");
    if(!allowance)return;
    if(after==After::another_button){fixture::step(at);pad(0x4000,at+1);at+=16;}
    if(after==After::trigger){fixture::step(at);pad(0,at+1,255);at+=16;}
    if(after==After::caught) {
        f.airborne=false;f.rail_family=true;f.state=401;f.contacts=0xc000;++f.action_generation;++f.contact_generation;
        fixture::step(at);pad(0,at+1);at+=16;
        f.airborne=true;f.rail_family=false;f.state=201;f.contacts=0;++f.action_generation;++f.contact_generation;
    }
    if(after==After::landed || after==After::next_flight) {
        f.airborne=false;f.state=100;f.contacts=0xc000;++f.action_generation;++f.contact_generation;
        fixture::step(at);pad(0,at+1);
        check(!allowed(at+1),"on the ground a tap is over");at+=16;
        if(after==After::next_flight)take_off(at),at+=16;
    }
    for(;at<released+400;at+=16) {
        fixture::step(at);pad(0,at+1);
        const bool wanted=after==After::nothing && at+1-released<=allowance;
        check(allowed(at+1)==wanted,"a tap lasts its time and only while nothing else happened");
        check(cp::rail_entry(fixture::rider,at+1).unassisted_launch==false,"a flight is no takeoff");
    }
}
inline std::array<float,3> submitted{};
inline unsigned submits=0;
inline bool curve(const cp::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
    if(!e.rail_trajectory || !e.request.late_launch)return false;
    ++submits;submitted=applied=e.request.velocity;return true;
}
struct Late {
    bool asked=true;              // The layout wants it.
    std::uint64_t press=190;      // When the button goes down. The flight ends at 844.
    std::uint64_t release=5000;
    std::array<float,3> shift{-.2746f,0,0};
    bool noted=true,online_owner=true;
    std::uint16_t also=0;
    bool landing=false;
    bool target=true;             // The game goes on aiming at the rail, AC477 ten of ten.
    unsigned step=16;             // The Deck plays at 33.
    std::uint64_t pop=0;          // Until when the jump's own trick shows.
};
// What he was given sideways: the sum over the flight that was left.
inline float gained(const Late& c) {
    submits=0;submitted={};
    if(!setup(0,c.asked))return 99;
    const auto intent=cp::rail_entry(fixture::rider,112);
    check(intent.unassisted_launch && intent.decision==Decision::deny,"the takeoff is without the button");
    auto owner=fixture::rider;
    if(!c.online_owner)++owner.entity;
    if(c.noted)cp::note_unaided_launch(owner,intent,112,c.shift,.732f);
    take_off(127);
    grind_target::test_target->targeting=c.target;
    float way=0;
    for(std::uint64_t at=144;at<844;at+=c.step) {
        if(c.landing && at>=400 && at<400+c.step) {
            auto& f=fixture::observed;
            f.airborne=false;f.state=100;f.contacts=0xc000;++f.action_generation;++f.contact_generation;
            fixture::step(at);pad(0,at+1);take_off(at+16);continue;
        }
        if(c.pop && at<c.pop && fixture::observed.flip_id==-1){fixture::observed.flip_id=1;++fixture::observed.selection_generation;}
        if(c.pop && at>=c.pop && fixture::observed.flip_id==1){fixture::observed.flip_id=-1;++fixture::observed.selection_generation;}
        fixture::motion_velocity={submitted[0],3.37f-9.8f*static_cast<float>(at-112)*.001f,7};
        fixture::step(at);
        cp::execute_air_motion(3,at,curve);
        pad(at>=c.press && at<c.release?static_cast<std::uint16_t>(y|c.also):std::uint16_t{},at+1);
        way+=submitted[0]*static_cast<float>(c.step)*.001f;
    }
    check(submits<=1,"one correction in a flight");
    return way;
}
inline void late() {
    const auto close_to=[](float a,float b){return std::abs(a-b)<.03f;};
    check(close_to(gained({.asked=false}),0),"AC455 15:42:48, he flies past the rail");
    for(std::uint64_t press=130;press<700;press+=19) {
        const float way=gained({.press=press});
        const float most=.27f/1.7f*1000.f;
        if(844.f-static_cast<float>(press)>most+40)check(close_to(way,-.2746f),"pressed in time he ends at the rail");
        else check(close_to(way,0) || (way<-.2746f+.13f && way>-.2746f-.03f),"too late changes nothing, or he ends just short of the rail");
    }
    for(const std::uint64_t pop:{200u,320u,480u})
        check(close_to(gained({.press=190,.pop=pop}),-.2746f),"pressed while the jump's own trick still shows");
    check(close_to(gained({.press=250,.shift={.62f,0,0}}),.62f),"to the other side and further too");
    check(close_to(gained({.press=770}),0),"just before the landing it is too late");
    check(close_to(gained({.press=250,.shift={1.5f,0,0}}),0),"never faster than the limit");
    check(close_to(gained({.press=5000}),0),"without the button nothing pulls him");
    check(close_to(gained({.noted=false}),0),"without a rail in the game's plan nothing does");
    check(close_to(gained({.online_owner=false}),0),"another rider's plan is not his");
    check(close_to(gained({.press=190,.release=300}),0),"let go before the way down");
    check(close_to(gained({.also=0x4000}),0),"another button held stops it");
    check(close_to(gained({.press=440,.landing=true}),0),"a plan ends with its flight");
    check(close_to(gained({.target=false}),-.2746f),"and when the game has lost its aim");
    // AC477, all with the rail at x 51 and a step of 33 ms: pressed after takeoff, tapped
    // at the top, tapped just before the rail, a fast 50-50, and 20 degrees from either side.
    struct Ride {std::uint64_t press,release;float shift;const char* name;};
    for(const auto& ride:{Ride{200,5000,-.3877f,"held just after takeoff"},Ride{460,545,-.3778f,"tapped at the top"},
            Ride{545,625,-.2933f,"tapped just before the rail"},Ride{200,5000,-.2731f,"a fast 50-50"},
            Ride{200,5000,-.6830f,"from the left"},Ride{200,5000,.6089f,"from the right"}})
        for(unsigned lag=0;lag<33;lag+=8) {
            const float way=gained({.press=ride.press+lag,.release=ride.release+lag,.shift={ride.shift,0,0},.step=33});
            const bool there=std::abs(way-ride.shift)<.13f;
            if(!there)std::cerr<<"rail "<<ride.name<<" +"<<lag<<": "<<way<<" of "<<ride.shift<<'\n';
            check(there,ride.name);
        }
    grind_target::test_target.reset();
}
// The whole jump, with the game of lost_press_world.h: the Ollie's own stick playback, and
// a flip before the button. In AC477 a Varial Kickflip then a 5-0 missed the rail 4 of 4.
struct Jump {float way{};unsigned times{},flips{};bool noted{};std::string why;};
inline Jump jump(unsigned held,unsigned flip,unsigned press,unsigned release,bool asked,const survey::Timing& time) {
    using namespace survey;
    constexpr float shift=-.2680f;
    Jump result;
    submits=0;submitted={};
    World w;w.time=time;w.flight=21;w.hides_flip=true;
    w.tune=[&](cp::Definition& d) {
        d.observe_motion=true;d.rail_entry->late_launch_input=asked;
        cp::Rule r;r.action=cp::Action::rail_align;r.cancel_controls=0x37030;
        r.pattern.count=1;r.pattern.window_ms=150;r.pattern.required_tags=1;
        r.pattern.steps[0]={input::ControlSource::buttons,15,input::ControlEdge::press};
        d.rules.push_back(r);
    };
    fixture::motion_available=true;fixture::motion_missing=fixture::motion_state_mismatch=fixture::motion_owner_changed=false;
    fixture::motion_state_override=0;fixture::root_missing=fixture::root_nonfinite=false;
    fixture::motion_position={49.26f,1.08f,-2.3f};fixture::motion_velocity={0,0,7};
    grind_target::test_target=grind_target::Target{true,true,{}};
    std::uint64_t off=0;
    const auto since=[&] {return off?static_cast<unsigned>(fixture::diagnostic_clock-off):0u;};
    std::uint64_t before=0;
    w.polled=[&](unsigned) {
        const auto now=fixture::diagnostic_clock;
        const auto intent=cp::rail_entry(fixture::rider,now);
        if(!off && fixture::observed.state==103 && intent.unassisted_launch) {
            result.noted=true;off=before=now;
            cp::note_unaided_launch(fixture::rider,intent,now,{shift,0,0},.79f);
        }
        if(!off || since()>=790)return;
        result.way+=submitted[0]*static_cast<float>(now-before)*.001f;before=now;
        fixture::motion_velocity={submitted[0],3.67f-9.8f*static_cast<float>(since())*.001f,7};
        cp::execute_air_motion(3,now,curve);
#if defined(DINGOSDK_DEV_TOOLS)
        if(cp::LateLaunch row;cp::take_late_launch(row))result.why+=std::to_string(since())+' '+row.reason+"; ";
#endif
    };
    w.pad=[&](unsigned at) {
        input::PadOutput p{};
        if(at>=200 && at<200+held)p.buttons|=0x1000;
        const auto t=since();
        if(off && flip && t>=flip && t<flip+80)p.buttons|=0x4000;
        if(off && press && t>=press && t<release)p.buttons|=y;
        return p;
    };
    w.run(60);
    result.times=submits;result.flips=static_cast<unsigned>(w.started.size());
    grind_target::test_target.reset();
    return result;
}
inline void jumps() {
    survey::catalog();
    for(const unsigned poll:{8u,16u,30u})for(unsigned offset=0;offset<poll;offset+=5)for(const unsigned held:{120u,200u}) {
        const survey::Timing time{poll,offset};
        const auto plain=jump(held,0,0,0,true,time);
        check(plain.noted && !plain.times,"an Ollie without the button is left alone");
        check(!jump(held,0,120,2000,false,time).times,"nor where the layout doesn't ask");
        for(const unsigned press:{90u,200u,330u,430u}) {
            const auto ride=jump(held,0,press,press<400?2000u:press+120u,true,time);
            if(ride.times!=1 || ride.way>-.15f)std::cerr<<"rail jump poll "<<poll<<'+'<<offset<<" held "<<held<<" press "<<press<<": "<<ride.times<<' '<<ride.way<<' '<<ride.why<<'\n';
            check(ride.times==1 && ride.way<-.15f && ride.way>-.30f,"from a real Ollie he reaches the rail");
        }
        for(const unsigned flip:{70u,130u}) {
            const auto ride=jump(held,flip,470,2000,true,time);
            if(ride.flips!=1 || ride.times!=1 || ride.way>-.15f)std::cerr<<"rail flip poll "<<poll<<'+'<<offset<<" held "<<held<<" flip "<<flip<<": "<<ride.flips<<' '<<ride.times<<' '<<ride.way<<' '<<ride.why<<'\n';
            check(ride.flips==1 && ride.times==1 && ride.way<-.15f,"and after a flip");
        }
    }
}
inline void run() {
    for(const unsigned allowance:{0u,120u,250u})tap(allowance,After::nothing);
    for(const auto after:{After::another_button,After::trigger,After::caught,After::landed,After::next_flight})tap(250,after);
    late();
    check(!cp::RailEntryPolicy{15,0x37030,true,251,false}.valid() && !cp::RailEntryPolicy{15,0x37030,false,0,true}.valid(),
        "a tap has a limit and a held back takeoff needs one");
    cp::cancel_all();fixture::reset_frame();
}
}
