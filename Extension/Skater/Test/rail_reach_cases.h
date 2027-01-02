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
    auto flip=def.rules.front();flip.action=cp::Action::kickflip;flip.pattern.steps[0].code=14;flip.cancel_controls=0;
    def.rules.push_back(flip);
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
inline float longer=0;
inline unsigned submits=0,strangers_moved=0;
inline bool curve(const cp::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
    if(!e.rail_trajectory || !e.request.late_launch)return false;
    ++submits;submitted=applied=e.request.velocity;longer=e.request.kept;return true;
}
// The game runs every skater near him through the same hook, before him and after him.
// None of them may use up what was asked for him, or be moved by it.
inline void everyone(std::uint64_t at,cp::AirMotionWriter writer) noexcept {
    const auto nobody=[](const cp::AirMotionExecution&,std::array<float,3>&) noexcept {++strangers_moved;return false;};
    for(const std::uintptr_t other:{71u,72u})cp::execute_air_motion(other,at,nobody);
    cp::execute_air_motion(3,at,writer);
    cp::execute_air_motion(73,at,nobody);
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
    unsigned tap=0;               // How long a button let go still counts.
    bool flip=false;              // The board turns under him: its own speed is not his.
    std::uint64_t flicked=0;      // When the flip's button went down, for 30 ms.
    std::uint16_t trick=0x4000;   // The button that was, or one that flips nothing.
    unsigned refused=0;           // So many writes come when the button is not known for a moment.
};
// How long he had from the correction on, and the steps of it that the button did not count.
inline float had=0;
inline float flight_497=0; // And how long he had flown when it was asked for.
inline unsigned uncounted=0;
// What he was given sideways: the sum over the flight that was left.
inline float gained(const Late& c) {
    submits=0;submitted={};had=longer=0;uncounted=0;
    if(!setup(c.tap,c.asked))return 99;
    const auto intent=cp::rail_entry(fixture::rider,112);
    check(intent.unassisted_launch && intent.decision==Decision::deny,"the takeoff is without the button");
    auto owner=fixture::rider;
    if(!c.online_owner)++owner.entity;
    if(c.noted)cp::note_unaided_launch(owner,intent,112,c.shift,.732f,c.flip?std::array<float,3>{0,3.37f,7}:std::array<float,3>{});
    take_off(127);
    grind_target::test_target->targeting=c.target;
    // He comes down where the plain jump does, later when he was kept up.
    constexpr float g=9.8f,level=3.37f*.732f-.5f*g*.732f*.732f;
    float way=0,height=3.37f*.032f-.5f*g*.032f*.032f,rise=3.37f-g*.032f;
    bool kept=false;
    unsigned stalls=0;
    for(std::uint64_t at=144;rise>0 || height>level;at+=c.step) {
        if(c.landing && at>=400 && at<400+c.step) {
            auto& f=fixture::observed;
            f.airborne=false;f.state=100;f.contacts=0xc000;++f.action_generation;++f.contact_generation;
            fixture::step(at);pad(0,at+1);take_off(at+16);continue;
        }
        if(c.pop && at<c.pop && fixture::observed.flip_id==-1){fixture::observed.flip_id=1;++fixture::observed.selection_generation;}
        if(c.pop && at>=c.pop && fixture::observed.flip_id==1){fixture::observed.flip_id=-1;++fixture::observed.selection_generation;}
        const float dt=static_cast<float>(c.step)*.001f;
        fixture::motion_velocity={submitted[0],rise,7};
        // AC485, step 17118: 0.28 m/s to the side and 0.4 m/s down that are only the board's.
        if(c.flip && !kept){fixture::motion_velocity[0]+=.278f;fixture::motion_velocity[1]-=.4f;}
        fixture::step(at);
        // AC497, step 26323: one step after the press the controller's read was not known.
        const bool stale=at>=c.press && stalls<c.refused;
        everyone(at+(stale?70:0),curve);
        if(stale && cp::rail_entry(fixture::rider,at).decision==Decision::allow)++stalls;
        if(submits && !kept){kept=true;rise=submitted[1];flight_497=static_cast<float>(at-c.step-112)*.001f;}
        if(kept)had+=dt;
        height+=rise*dt-.5f*g*dt*dt;rise-=g*dt;
        std::uint16_t down=at>=c.press && at<c.release?static_cast<std::uint16_t>(y|c.also):std::uint16_t{};
        if(c.flicked && at>=c.flicked && at<c.flicked+40)down|=c.trick;
        pad(down,at+1);
        way+=submitted[0]*static_cast<float>(c.step)*.001f;
        if(kept && at>=c.press && !allowed(at+1))++uncounted;
    }
    check(submits<=1,"one correction in a flight");
    return way;
}
// AC485, a Varial Kickflip and then the button, six tries: he was steered to the rail with
// 0.2 to 0.3 s of the jump left, the board still beside him, and fell beside it.
inline void after_flip() {
    for(std::uint64_t press=400;press<700;press+=11)for(const unsigned step:{16u,33u}) {
        const float way=gained({.press=press,.step=step,.flip=true});
        const bool early=press<600,good=!early || (submits==1 && std::abs(way+.2746f)<.05f && had>=.32f);
        if(!good)std::cerr<<"flip then rail, press "<<press<<" step "<<step<<": "<<way<<" in "<<had<<'\n';
        check(good,"after a flip he gets to the rail with time for the board to be under him");
        check(had<.55f && longer<.16f,"and is not kept up for longer than that");
        check(submitted[1]<.41f,"nor lifted: his own path may still rise when the board no longer does");
    }
    // The deck's own order: the flip's button, and the rail's 0.35 s later.
    for(std::uint64_t flick=150;flick<=230;flick+=10)for(const unsigned step:{16u,33u}) {
        const float way=gained({.press=flick+350,.step=step,.flip=true,.flicked=flick});
        check(submits==1 && std::abs(way+.2746f)<.05f && had>=.32f && longer>0,"a flip that is done gets its time");
    }
    // Flicked so late that the board still turns when he is there: nothing is added to the jump.
    for(std::uint64_t flick=460;flick<760;flick+=10)for(const unsigned step:{16u,33u}) {
        gained({.press=flick+40,.step=step,.flip=true,.flicked=flick});
        check(longer==0,"a flip that cannot be done in time stays a fall");
    }
}
// What the game makes of a request once it aims at the rail, from the 50 rides of AC485 to
// AC497. It bends the path so that his body would be over the rail at the rail's own height,
// whatever was asked for sideways. The board hangs under him and swings back in after a flip.
struct Ride497 {float beside{},body{},up{};}; // His way to the rail, his height over it, and the speed up.
inline bool caught_497(const Ride497& c) {
    constexpr float g=9.8f,dt=1.f/30;
    const float end=(c.up+std::sqrt(c.up*c.up+2*g*c.body))/g;
    constexpr std::array swing{.27f,.27f,.26f,.245f,.225f,.20f,.185f,.17f,.155f,.14f,.125f,.11f,.10f,.09f};
    for(unsigned i=1;i<swing.size();++i) {
        const float t=static_cast<float>(i)*dt;
        // Within .32 m of the rail at the end of a step the game takes the board, in the next one.
        const float beside=c.beside*(1-t/end)+swing[i-1];
        const float over=c.body+c.up*t-.5f*g*t*t-.84f;
        const float next=c.body+c.up*(t+dt)-.5f*g*(t+dt)*(t+dt)-.84f;
        if(over<=0)return false;
        if(beside<=.32f && next>-.02f)return true;
    }
    return false;
}
// AC497, a Varial Kickflip and the button 0.35 to 0.4 s later, six tries: two were caught and
// four fell. All were steered to the rail. What the game flew is checked against that first.
inline void into_grind() {
    struct Try {const char* name;float beside,body,up;std::uint64_t flick,press;bool caught;};
    constexpr std::array tries{Try{"27407",.2715f,1.42f,-.30f,40,440,true},Try{"27644",.3874f,1.39f,-.19f,44,444,false},
        Try{"27843",.3944f,1.42f,.04f,32,432,false},Try{"28044",.3070f,1.42f,.11f,32,430,true},
        Try{"28281",.3953f,1.42f,.04f,37,437,false},Try{"28489",.3928f,1.39f,-.19f,28,428,false}};
    for(const auto& t:tries)
        check(caught_497({t.beside,t.body,t.up})==t.caught,"the picture of the game's path tells the six tries apart");
    for(const auto& t:tries)for(const unsigned step:{16u,33u})for(const int side:{-1,1})for(unsigned lag=0;lag<33;lag+=8) {
        // The launch of these logs is at 112 here.
        const float way=gained({.press=112+t.press+lag,.shift={static_cast<float>(side)*t.beside,0,0},.step=step,.flip=true,.flicked=112+t.flick+lag});
        // His body is where the plain jump has it when the request is made.
        const float flown=flight_497;
        const float body=.888f+3.37f*flown-4.9f*flown*flown;
        // Half a step later than all six there is no longer time for the furthest, and he rides on.
        const bool good=submits?caught_497({t.beside,body,submitted[1]}):lag>16;
        if(!good)std::cerr<<"flip into grind "<<t.name<<" step "<<step<<" lag "<<lag<<": times "<<submits<<" way "<<way<<" body "<<body<<" up "<<submitted[1]<<" longer "<<longer<<'\n';
        check(good,"a flip into a grind is caught");
        check(longer<=.201f && submitted[1]<=.61f,"and nobody sees him float");
    }
    // Too far or too late for it: he is left alone, lands beside the rail and rides on.
    for(const float wide:{.60f,.70f,.90f})for(const unsigned step:{16u,33u}) {
        gained({.press=552,.shift={wide,0,0},.step=step,.flip=true,.flicked=150});
        check(!submits,"a rail he would come down just beside is left alone");
    }
    // A grab or a direction leaves the board under him: as far as ever, and not kept up for it.
    for(const std::uint16_t other:{std::uint16_t{0x2000},std::uint16_t{0x0001},std::uint16_t{0x0004}})for(const unsigned step:{16u,33u}) {
        const float way=gained({.press=440,.shift={.58f,0,0},.step=step,.flicked=150,.trick=other});
        check(submits==1 && std::abs(way-.58f)<.05f && longer<.10f,"after a grab he gets there as without one");
    }
    for(std::uint64_t press=440;press<840;press+=7)for(const float beside:{.1f,.2f,.3f,.4f,.5f,.6f}) {
        gained({.press=press,.shift={beside,0,0},.step=33,.flip=true,.flicked=140});
        const float body=.888f+3.37f*flight_497-4.9f*flight_497*flight_497;
        const bool good=!submits || caught_497({beside,body,submitted[1]});
        if(!good)std::cerr<<"flip, press "<<press<<" beside "<<beside<<" body "<<body<<" up "<<submitted[1]<<'\n';
        check(good,"steered means caught");
    }
}
// A tap while the rail is near. At the top of the jump and just before the rail it ran out
// 0.17 s and one step before he was there (AC485, steps 13394 and 13636): he stood on the rail.
inline void tapped() {
    for(std::uint64_t press=330;press<680;press+=10)for(const unsigned length:{20u,50u,80u})for(const unsigned step:{16u,33u}) {
        if(length<=step)continue; // The controller is read once a step here.
        const float way=gained({.press=press,.release=press+length,.step=step,.tap=250});
        const bool good=press>600 || (submits==1 && std::abs(way+.2746f)<.13f && !uncounted);
        if(!good)std::cerr<<"tap "<<press<<'+'<<length<<" step "<<step<<": "<<way<<" times "<<submits<<" not counted "<<uncounted<<'\n';
        check(good,"a tap near the rail counts until he is there");
    }
    gained({.press=440,.release=500,.also=0x4000,.tap=250});
    check(!submits,"not with another button");
    gained({.press=440,.release=500,.noted=false,.tap=250});
    check(!submits && !allowed(900),"without a rail a tap lasts its own time");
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
    for(const unsigned step:{16u,33u}) {
        check(std::abs(gained({.press=440,.release=520,.step=step,.tap=250,.refused=1})+.2746f)<.13f && submits==1,"a write refused once is asked for again");
        check(std::abs(gained({.press=470,.step=step,.refused=2})+.2746f)<.13f && submits==1,"and twice");
        check(close_to(gained({.press=470,.step=step,.refused=5}),0),"but not for ever");
    }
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
        everyone(now,curve);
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
// A rail the game does not aim at, because the plain jump ends too far beside it. The
// numbers are the street kerb of AC479: 0.17 m beside it at the takeoff, away over it
// at 0.93 m/s, down 0.51 m past it, three of three. The kerb is two pieces end to end.
struct Kerb {
    unsigned reach_cm=100;
    float off=.51f;               // How far past the kerb the plain jump ends.
    std::uint64_t press=60,release=5000;
    std::vector<cp::RailEdge> edges{{{57.15f,-.01f,2.f},{57.15f,-.01f,8.607f}},{{57.15f,-.01f,8.607f},{57.15f,-.01f,17.075f}}};
    std::optional<bool> clear{true};  // What the line to the rail says. Nothing: nobody looks.
    std::uint16_t also=0;
    std::uint8_t trigger=0;
    float speed=6.9f,rise=3.37f,swing=0;
    unsigned step=33,poll=8;
    bool planned=false;           // The game held back a plan of its own.
    bool other=false;             // The edges are for another rider.
};
struct Ridden {float end{};unsigned times{},looks{};std::uint64_t at{};};
constexpr float kerb_x=57.15f;
inline Ridden kerb(const Kerb& c) {
    Ridden result;submits=0;submitted={};
    if(!setup(0,true))return result;
    cp::cancel_all();
    auto def=definition();
    def.control_order={13,14,15,12,8,16,6,9,17,7};def.capture_buttons=0xf38f;def.capture_axes=12;
    auto& rule=def.rules.front();rule.action=cp::Action::rail_align;
    rule.pattern.steps[0].code=15;rule.cancel_controls=0x37030;
    def.rail_entry=cp::RailEntryPolicy{15,0x37030,true,0,true,c.reach_cm};def.capture_triggers=3;def.observe_motion=true;
    fixture::observed.sampled_at=100;
    constexpr float g=9.8f;
    const float flight=2*c.rise/g,z0=6.77f;
    const float vx=(c.off+.17f)/flight;
    const auto place=[&](float t,float extra) {
        fixture::motion_position={kerb_x-.17f+vx*t+extra,.09f+c.rise*t-.5f*g*t*t,z0+c.speed*t};
    };
    fixture::motion_velocity={vx,0,c.speed};place(0,0);
    check(cp::configure("reach",def,100).empty(),"kerb fixture configures");
    pad(0,100);fixture::step(110);pad(0,111);
    const auto intent=cp::rail_entry(fixture::rider,112);
    if(c.planned)cp::note_unaided_launch(fixture::rider,intent,112,{-.3f,0,0},flight);
    constexpr std::uint64_t start=127;
    take_off(start);grind_target::test_target->targeting=false;
    float extra=0;
    std::uint64_t next=start+c.step;
    for(std::uint64_t at=start+2;at<start+static_cast<std::uint64_t>(flight*1000);++at) {
        const float t=static_cast<float>(at-start)*.001f;
        extra+=submitted[0]!=0?(submitted[0]-vx)*.001f:0;
        if(at==next) {
            next+=c.step;place(t,extra);
            const float swing=t<.17f?c.swing:0;
            fixture::motion_velocity={(submitted[0]!=0?submitted[0]:vx)+swing,c.rise-g*t,c.speed};
            fixture::step(at,c.step>20?30:60);
            const auto old=submits;
            everyone(at,curve);
            if(submits!=old)result.at=at-start;
            auto rider=fixture::rider;if(c.other)++rider.entity;
            if(const auto search=cp::rail_search(rider)) {
                std::vector<cp::RailEdge> found;
                for(const auto& e:c.edges)for(const auto& p:search->centers) {
                    bool in=true;
                    for(unsigned i=0;i<3;++i)in=in && std::max(e.from[i],e.to[i])>=p[i]-1.2f && std::min(e.from[i],e.to[i])<=p[i]+1.2f;
                    if(in){found.push_back(e);break;}
                }
                cp::note_rail_edges(rider,search->id,found);
            }
        }
        if((at-start)%16==5)if(const auto line=cp::rail_sight()) {
            ++result.looks;
            if(c.clear)cp::note_rail_sight(line->id,*c.clear);
        }
        if((at-start)%c.poll==1) {
            const bool down=at-start>=c.press && at-start<c.release;
            pad(static_cast<std::uint16_t>((down?y:0)|(down?c.also:0)),at,down?c.trigger:std::uint8_t{});
        }
    }
    result.end=c.off+extra;result.times=submits;
    check(submits<=1,"one correction in a flight");
    return result;
}
inline void kerbs() {
    const auto there=[](const Ridden& r){return r.times==1 && std::abs(r.end)<.20f;};
    const auto alone=[](const Ridden& r){return !r.times && r.end>.5f-.02f;};
    const auto say=[](const char* name,const Kerb& c,const Ridden& r) {
        std::cerr<<"kerb "<<name<<" step "<<c.step<<" poll "<<c.poll<<": off "<<c.off<<" press "<<c.press<<" ends "<<r.end<<" times "<<r.times<<" at "<<r.at<<" looks "<<r.looks<<'\n';
    };
    const auto want=[&](bool good,const char* name,const Kerb& c,const Ridden& r){if(!good)say(name,c,r);check(good,name);};
    for(const unsigned step:{16u,33u})for(const unsigned poll:{4u,8u,16u})for(const std::uint64_t press:{0u,30u,60u,130u,200u}) {
        const Kerb c{.press=press,.step=step,.poll=poll};
        const auto r=kerb(c);want(there(r),"AC479, Y held and he takes the kerb",c,r);
    }
    for(const float off:{.46f,.52f,.68f,.80f,-.50f,-.80f}) {
        const Kerb c{.off=off};const auto r=kerb(c);want(there(r),"from either side, up to 0.8 m",c,r);
    }
    {const Kerb c{.off=1.2f};const auto r=kerb(c);want(!r.times,"never further than asked",c,r);}
    {const Kerb c{.reach_cm=45};const auto r=kerb(c);want(alone(r),"nor than the layout allows",c,r);}
    {const Kerb c{.reach_cm=0};const auto r=kerb(c);want(alone(r) && !r.looks,"off unless asked for",c,r);}
    {const Kerb c{.press=5000};const auto r=kerb(c);want(alone(r) && !r.looks,"without the button nothing pulls him",c,r);}
    {const Kerb c{.press=30,.release=90};const auto r=kerb(c);want(alone(r),"let go in time nothing pulls him",c,r);}
    {const Kerb c{.press=640};const auto r=kerb(c);want(alone(r),"too late to get there",c,r);}
    {const Kerb c{.clear=false};const auto r=kerb(c);want(alone(r) && r.looks>1,"a wall in between, looked at again",c,r);}
    {const Kerb c{.clear=std::nullopt};const auto r=kerb(c);want(alone(r),"nobody looked, so nobody knows",c,r);}
    {const Kerb c{.also=0x4000};const auto r=kerb(c);want(alone(r),"another button held stops it",c,r);}
    {const Kerb c{.trigger=255};const auto r=kerb(c);want(alone(r),"and so does a trigger",c,r);}
    {const Kerb c{.other=true};const auto r=kerb(c);want(alone(r),"another rider's rails are not his",c,r);}
    {const Kerb c{.edges={}};const auto r=kerb(c);want(alone(r),"no rail, no pull",c,r);}
    {const Kerb c{.speed=.9f,.rise=6};const auto r=kerb(c);want(!r.times,"up and down at a lip the button is not for a rail",c,r);}
    {const Kerb c{.speed=2.6f,.rise=6};const auto r=kerb(c);want(!r.times,"nor off a steep ramp",c,r);}
    {const Kerb c{.swing=1.9f};const auto r=kerb(c);want(there(r),"a launch that swings him first, AC479 step 14152",c,r);}
    // A rail that ends before he comes down, one that begins behind it, and one he leaves behind.
    {const Kerb c{.edges={{{kerb_x,0,2},{kerb_x,0,9.5f}}}};const auto r=kerb(c);want(alone(r),"a rail that ends before he lands",c,r);}
    {const Kerb c{.edges={{{kerb_x,0,12.4f},{kerb_x,0,20}}}};const auto r=kerb(c);want(alone(r),"one that begins further on",c,r);}
    // A raised rail is met earlier on the way down, one he cannot get up to never.
    {const Kerb c{.edges={{{57.05f,.35f,2},{57.05f,.35f,20}}}};const auto r=kerb(c);want(r.times==1,"a raised rail",c,r);}
    {const Kerb c{.edges={{{kerb_x,1.4f,2},{kerb_x,1.4f,20}}}};const auto r=kerb(c);want(alone(r),"one above his jump",c,r);}
    // Two in reach: the nearer one to his way, in either order, also when it turns away from him.
    const cp::RailEdge near_one{{57.15f,0,2},{57.15f,0,20}},far_one{{58.5f,0,2},{58.5f,0,20}},across{{57.0f,0,9.f},{57.6f,0,12.6f}};
    for(const bool order:{false,true}) {
        const Kerb c{.edges=order?std::vector{near_one,far_one}:std::vector{far_one,near_one}};
        const auto r=kerb(c);want(there(r),"the nearer of two rails",c,r);
    }
    {const Kerb c{.edges={near_one,across}};const auto r=kerb(c);want(r.times==1 && r.end>.15f && r.end<.45f,"at a slant and nearer",c,r);}
    {const Kerb c{.planned=true};const auto r=kerb(c);want(r.times==1 && !r.looks,"the game's own plan comes first",c,r);}
    grind_target::test_target.reset();
}
// Two jumps past one street kerb as played on AC495, in steps of a thirtieth: where the board was
// and how fast each step measured it. The launch swings it for the first quarter of a second.
// The one pressed right at the takeoff is the lower jump, and the one that missed.
struct Played {float x,z,vx,vz,height;};
constexpr std::array missed{
    Played{56.9855f,6.9267f,.218f,5.821f,.318f},Played{56.9965f,7.1387f,.279f,6.194f,.457f},
    Played{57.1127f,7.4056f,3.171f,6.701f,.553f},Played{57.1634f,7.6852f,1.396f,6.981f,.631f},
    Played{57.2086f,7.9620f,1.312f,6.996f,.689f},Played{57.2471f,8.2255f,1.299f,7.002f,0},
    Played{57.2797f,8.4723f,1.284f,7.011f,0},Played{57.3198f,8.6987f,1.166f,6.720f,0},
    Played{57.3573f,8.9271f,1.105f,6.787f,0},Played{57.3925f,9.1567f,1.050f,6.869f,0},
    Played{57.4282f,9.3904f,1.112f,7.049f,0},Played{57.4652f,9.6256f,1.108f,7.049f,0},
    Played{57.5024f,9.8563f,1.127f,6.917f,0},Played{57.5401f,10.0836f,1.159f,6.826f,0},
    Played{57.5781f,10.3160f,1.154f,6.991f,0},Played{57.6101f,10.5435f,.967f,6.849f,0},
    Played{57.6443f,10.7679f,1.030f,6.728f,0},Played{57.6865f,10.9933f,1.266f,6.718f,0},
    Played{57.7351f,11.2220f,1.456f,6.815f,0}};
constexpr std::array caught{
    Played{56.9963f,6.9913f,.199f,5.790f,.322f},Played{57.0093f,7.2016f,.344f,6.134f,.469f},
    Played{57.1090f,7.4647f,2.693f,6.708f,.578f},Played{57.1519f,7.7405f,1.179f,6.908f,.668f},
    Played{57.1892f,8.0138f,1.105f,6.920f,.739f},Played{57.2194f,8.2741f,1.087f,6.927f,0},
    Played{57.2389f,8.5184f,.992f,6.946f,0},Played{57.2609f,8.7446f,.628f,6.777f,0},
    Played{57.2858f,8.9744f,.740f,6.874f,0},Played{57.3103f,9.2035f,.733f,6.867f,0},
    Played{57.3353f,9.4316f,.739f,6.833f,0},Played{57.3650f,9.6638f,.928f,6.968f,0},
    Played{57.3947f,9.8942f,.884f,6.905f,0}};
struct Replayed {unsigned times{},steps{};float left{},end{},ahead{};std::string why;};
inline Replayed replay(std::span<const Played> ride,float rising,float down,unsigned poll,unsigned offset,std::uint64_t press) {
    Replayed result;submits=0;submitted={};
    if(!setup(0,true))return result;
    cp::cancel_all();
    auto def=definition();
    def.control_order={13,14,15,12,8,16,6,9,17,7};def.capture_buttons=0xf38f;def.capture_axes=12;
    auto& rule=def.rules.front();rule.action=cp::Action::rail_align;
    rule.pattern.steps[0].code=15;rule.cancel_controls=0x37030;
    def.rail_entry=cp::RailEntryPolicy{15,0x37030,true,0,true,100};def.capture_triggers=3;def.observe_motion=true;
    fixture::observed.sampled_at=100;fixture::motion_position={56.97f,.19f,6.73f};fixture::motion_velocity={.88f,0,5.9f};
    check(cp::configure("reach",def,100).empty(),"replay fixture configures");
    pad(0,100);fixture::step(110,30);pad(0,111);
    constexpr std::uint64_t start=127;
    take_off(start);grind_target::test_target->targeting=false;
    const std::array<cp::RailEdge,2> edges{{{{57.15f,-.01f,2.f},{57.15f,-.01f,8.607f}},{{57.15f,-.01f,8.607f},{57.15f,-.01f,17.075f}}}};
    unsigned place=0;
    for(std::uint64_t at=start+2;place<ride.size() && !submits;++at) {
        if((at-start)*3>=(place+1)*100) {
            const auto& row=ride[place];
            // The log has no height after the fifth step. From there he only falls.
            const float t=(static_cast<float>(place)-4.f)/30.f;
            const float height=row.height>0?row.height:ride[4].height+rising*t-4.9f*t*t;
            fixture::motion_position={row.x,height,row.z};
            fixture::motion_velocity={row.vx,rising-9.8f*t,row.vz};
            // The physics history has him from the third step on.
            fixture::motion_available=place>=2;
            fixture::step(at,30);everyone(at,curve);
            ++place;
            if(submits){result.steps=place;result.left=down-static_cast<float>(place)/30.f;result.end=row.x+submitted[0]*result.left;result.ahead=submitted[2];}
            if(const auto search=cp::rail_search(fixture::rider))cp::note_rail_edges(fixture::rider,search->id,edges);
        }
        if((at-start)%16==offset%16)if(const auto line=cp::rail_sight())cp::note_rail_sight(line->id,true);
        if((at-start)%poll==offset%poll)pad(at-start>=press?y:std::uint16_t{},at);
#if defined(DINGOSDK_DEV_TOOLS)
        if(cp::LateLaunch row;cp::take_late_launch(row))result.why+=std::to_string(place)+' '+row.reason+"; ";
#endif
    }
    fixture::motion_available=true;result.times=submits;
    return result;
}
inline void played() {
    for(const unsigned poll:{4u,8u,16u})for(unsigned offset=0;offset<poll;offset+=3) {
        const auto low=replay(missed,1.57f,19.f/30.f,poll,offset,5),high=replay(caught,1.95f,24.f/30.f,poll,offset,35);
        for(const auto* r:{&low,&high}) {
            const bool good=r->times==1 && r->left>=(r==&low?.35f:.39f) && std::abs(r->end-57.15f)<.1f;
            if(!good)std::cerr<<(r==&low?"low":"high")<<" jump poll "<<poll<<'+'<<offset<<": step "<<r->steps<<" left "<<r->left<<" ends "<<r->end<<' '<<r->why<<'\n';
            check(good,"AC495, he is steered to the kerb while there is time");
            check(r->ahead<7.1f,"and goes on no faster than he went");
        }
    }
}
inline void run() {
    played();
    kerbs();
    for(const unsigned allowance:{0u,120u,250u})tap(allowance,After::nothing);
    for(const auto after:{After::another_button,After::trigger,After::caught,After::landed,After::next_flight})tap(250,after);
    late();after_flip();into_grind();tapped();
    check(!cp::RailEntryPolicy{15,0x37030,true,251,false}.valid() && !cp::RailEntryPolicy{15,0x37030,false,0,true}.valid(),
        "a tap has a limit and a held back takeoff needs one");
    check(!strangers_moved,"no other skater is moved by what he asked for");
    cp::cancel_all();fixture::reset_frame();
}
}
