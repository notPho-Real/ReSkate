#pragma once
// A Manual flicked just before a curb. The lift takes the wheels off the ground
// before the front ones have come up, and they come back one truck at a time.
// In AC497 the flick was over about 0.25 s before the curb: of three tries one
// became a Manual on top of it and two were forgotten.
namespace curb_manual_cases {
using namespace dingosdk;
namespace cp=control_program;
struct Curb {
    unsigned hz=30;
    unsigned wait=250;        // From the end of the flick to the first step without wheels.
    unsigned first=0x8000;    // The truck that comes down first, or both.
    unsigned uneven=2;        // For how many steps.
    bool nose{},pressed{},falls{},crossed=true;
    unsigned air=3;           // Steps the game calls a flight.
};
struct Result { bool balanced{};unsigned at{}; };
inline Result ride(const Curb& curb) {
    constexpr unsigned X=0x4000,flicked=340;
    const unsigned gap=1000/curb.hz,end=3200,from=flicked+curb.wait;
    cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
    fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
    auto def=definition();def.capture_triggers=3;def.observe_motion=def.observe_contacts=true;
    def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
    def.rules[0].action=curb.nose?cp::Action::balance_front:cp::Action::balance_rear;
    auto& pair=def.rules[0].pattern;
    pair.count=2;pair.opposed_axis=pair.inclusive_boundary=true;pair.window_ms=450;pair.required_tags=2;
    pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
        input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
    if(curb.nose)std::swap(pair.steps[0],pair.steps[1]);
    auto air=def.rules[0];air.pattern.required_tags=1;def.rules.push_back(air);
    def.balance=skater_control::BalancePolicy{1500,1500,500,0xf030,0x9030,3,0};
    def.balance->flight_ms=60000;def.balance->level_ms=400;
    def.press_wait=cp::PressWaitPolicy{250,300,250,false,true,650};
    // State, mode, trucks and steps as the log has them: lifted, two steps of 103,
    // the flight, 103 again, riding with no wheel down, one truck, both.
    struct Leg { unsigned state,mode,trucks,steps; };
    const std::array<Leg,6> legs{Leg{100,1,0,3},Leg{103,0,0,curb.air?2u:0u},Leg{200,2,0,curb.air},Leg{103,2,0,curb.air?1u:0u},Leg{100,1,0,1},Leg{100,1,curb.first,curb.uneven}};
    skater_control::State native;input::PadOutput pad{};
    std::int16_t stick{};unsigned pressed_for{},hop_step{};
    const auto publish=[&](unsigned at) {
        skater_control::Sample sample{true,100,1};
        bool hop=false;
        if(curb.crossed && at>=from) {
            unsigned n=hop_step++;
            for(const auto& leg:legs) {
                if(n<leg.steps) {sample={true,leg.state,leg.mode};sample.words[1]=leg.trucks;hop=true;break;}
                n-=leg.steps;
            }
        }
        if(!hop) {
            // The game needs about 0.2 s of the stick, on four wheels, to lift a truck.
            pressed_for=stick?pressed_for+gap:0;
            sample.words[1]=pressed_for>=200?(stick<0?0x4000u:0x8000u):0xc000u;
        } else pressed_for=0;
        if(curb.falls && hop_step>6)sample.state=504;
        fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/static_cast<float>(curb.hz));
        fixture::diagnostic_sample=sample;
        if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,1.f/static_cast<float>(curb.hz),false});
    };
    publish(100);
    check(cp::configure("curb",def,100).empty(),"config");
    Result result;
    for(unsigned at=101;at<end && !result.balanced;++at) {
        if((at-100)%gap==0)publish(at);
        if(at%8)continue;
        const int up=curb.nose?-29200:29200;
        pad.left_y=static_cast<std::int16_t>(at>=180 && at<236?up:at>=272 && at<flicked?-up:0);
        pad.buttons=curb.pressed && at>=from+180 && at<from+260?X:0;
        fixture::diagnostic_active=true;fixture::diagnostic_clock=at;
        cp::tick(at,true);
        cp::observe(0,pad,at,true);
        auto out=pad;cp::mask(0,out);stick=out.right_y;
        const auto status=cp::status("curb");
        // A program renews its hold in every frame.
        if(status && (status->balance.pending || status->balance.holding))
            (void)cp::hold("curb",cp::Hold::balance,true,at,status->balance.input_sequence);
        result.balanced=status && status->balance.supported;result.at=at;
    }
    fixture::diagnostic_active=false;
    cp::release("curb");
    return result;
}
inline void run() {
    for(const unsigned hz:{30u,60u})for(const bool nose:{false,true}) {
        check(ride({hz,250,0,0,nose,false,false,false}).balanced,"a Manual on the flat");
        for(const unsigned wait:{0u,40u,90u,140u,170u})for(const unsigned first:{0x8000u,0x4000u,0xc000u})for(const unsigned uneven:{1u,2u,4u}) {
            const auto seen=ride({hz,wait,first,uneven,nose});
            if(!seen.balanced)std::cerr<<hz<<" Hz nose "<<nose<<" curb after "<<wait<<" truck "<<std::hex<<first<<std::dec<<" for "<<uneven<<": no Manual\n";
            check(seen.balanced,"a Manual flicked before a curb goes on top of it");
        }
        for(const unsigned first:{0x8000u,0x4000u})
            check(ride({hz,90,first,2,nose,false,false,true,0}).balanced,"nor does a bump too small for a flight take it");
        check(!ride({hz,90,0x8000,2,nose,false,false,true,hz}).balanced,"a second in the air forgets it");
        check(!ride({hz,90,0x8000,2,nose,true}).balanced,"a trick pressed there is for something else");
        check(!ride({hz,90,0x8000,2,nose,false,true}).balanced,"no Manual after a fall");
    }
}
}
