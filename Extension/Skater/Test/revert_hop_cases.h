#pragma once
// A Manual flicked during a Revert, and the board hops before the turn is over.
// A flick is kept for 0.7 s. In AC457 and AC455 the board left the ground at
// the end of the Revert, and the turn's end took the flick with it.
namespace revert_hop_cases {
using namespace dingosdk;
namespace cp=control_program;
struct Hop {
    unsigned hz=30,from{},air{}; // When the wheels leave the ground, and for how long.
    bool nose{},pressed{},falls{};
};
inline bool balances(const Hop& hop) {
    constexpr unsigned X=0x4000;
    const unsigned gap=1000/hop.hz,end=3000;
    cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
    fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
    auto def=definition();def.capture_triggers=3;def.observe_motion=def.observe_contacts=true;
    def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
    def.rules[0].action=hop.nose?cp::Action::balance_front:cp::Action::balance_rear;
    auto& pair=def.rules[0].pattern;
    pair.count=2;pair.opposed_axis=pair.inclusive_boundary=true;pair.window_ms=450;pair.required_tags=2;
    pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
        input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
    if(hop.nose)std::swap(pair.steps[0],pair.steps[1]);
    auto air=def.rules[0];air.pattern.required_tags=1;def.rules.push_back(air);
    def.balance=skater_control::BalancePolicy{1500,1500,500,0xf030,0x9030,3,0};
    def.balance->flight_ms=60000;def.balance->level_ms=400;
    def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
    def.press_wait=cp::PressWaitPolicy{250,300,250,false,true,650};
    skater_control::State native;input::PadOutput pad{};
    std::int16_t stick{};unsigned pressed_for{};
    const unsigned land=hop.from+hop.air;
    const auto publish=[&](unsigned at) {
        const bool up=hop.air && at>=hop.from && at<land;
        skater_control::Sample sample{true,up?200u:at>=560 && at<std::min(hop.air?hop.from:900u,900u)?101u:100u,up?2u:1u};
        pressed_for=!up && stick && sample.state==100?pressed_for+1:0;
        const unsigned truck=stick<0?0x4000u:0x8000u;
        sample.words[1]=up?0u:pressed_for>2?truck:0xc000u;
        if(hop.falls && at>=hop.from)sample.state=504;
        fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/static_cast<float>(hop.hz));
        fixture::diagnostic_sample=sample;
        if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,1.f/static_cast<float>(hop.hz),false});
    };
    publish(100);
    check(cp::configure("hop",def,100).empty(),"config");
    bool turned=false,balanced=false;
    for(unsigned at=101;at<end;++at) {
        if((at-100)%gap==0)publish(at);
        if(at%8)continue;
        pad.right_trigger=at>=352 && at<400?255:0;
        const int up=hop.nose?-29200:29200;
        pad.left_y=static_cast<std::int16_t>(at>=640 && at<704?up:at>=720 && at<790?-up:0);
        pad.buttons=hop.pressed && at>=hop.from+80 && at<hop.from+160?X:0;
        fixture::diagnostic_active=true;fixture::diagnostic_clock=at;
        cp::tick(at,true);
        cp::observe(0,pad,at,true);
        if(!turned && at>=352)if(const auto edge=cp::press("hop",17,0,false,at))
            turned=cp::support_turn("hop",{17,edge->sequence,at+140,skater_control::RevertSide::frontside},at).empty();
        auto out=pad;cp::mask(0,out);stick=out.right_y;
        const auto status=cp::status("hop");
        // A program renews its hold in every frame.
        if(status && (status->balance.pending || status->balance.holding))
            (void)cp::hold("hop",cp::Hold::balance,true,at,status->balance.input_sequence);
        balanced=status && status->balance.supported;
        if(balanced)break;
    }
    fixture::diagnostic_active=false;
    check(turned,"the Revert starts");
    cp::release("hop");
    return balanced;
}
inline void run() {
    // The flick is over at 720 ms. So the wheels have to be back by about 1420.
    for(const unsigned hz:{30u,60u})for(const bool nose:{false,true}) {
        check(balances({hz,0,0,nose}),"a flick during a Revert balances");
        for(const unsigned from:{800u,850u,880u})for(const unsigned air:{70u,140u,250u,400u,500u}) {
            const bool kept=balances({hz,from,air,nose});
            if(!kept)std::cerr<<hz<<" Hz, off the ground at "<<from<<" for "<<air<<": no Manual\n";
            check(kept,"and also when the board hops out of the Revert");
        }
        check(!balances({hz,850,700,nose}),"a long flight forgets it");
        check(!balances({hz,850,250,nose,true}),"a trick pressed in the hop is for something else");
        check(!balances({hz,850,250,nose,false,true}),"no Manual after a fall");
    }
}
}
