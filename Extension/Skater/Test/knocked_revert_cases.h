#pragma once
// A Revert taken at a landing, and a bump throws the board up before it has begun to
// turn. AC491: RT was in time, he left the ground 46 ms later, was down again for two
// steps after 0.14 s, hopped once more, and there was no Revert.
namespace knocked_revert_cases {
using namespace dingosdk;
namespace cp=control_program;
struct Bump {
    unsigned hz=30;
    unsigned off{},air{};       // After the press: when the wheels leave, and for how long.
    unsigned down{},again{};    // How long he is down then, and the next hop.
    unsigned flick{};           // A Manual, flicked this long after the press.
    std::uint16_t button{};     // Another press, in the first hop.
    bool second_rt{},flat{},falls{},rail{};
};
struct Seen {bool admitted{},turned{},balanced{};unsigned at{};};
inline Seen play(const Bump& bump) {
    const unsigned gap=1000/bump.hz,press=352,end=3000;
    cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
    fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
    auto def=definition();def.capture_triggers=3;def.observe_motion=def.observe_contacts=true;
    def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
    def.rules[0].action=cp::Action::balance_rear;
    auto& pair=def.rules[0].pattern;
    pair.count=2;pair.opposed_axis=pair.inclusive_boundary=true;pair.window_ms=450;pair.required_tags=2;
    pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
        input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
    auto air=def.rules[0];air.pattern.required_tags=1;def.rules.push_back(air);
    def.balance=skater_control::BalancePolicy{1500,1500,500,0xf030,0x9030,3,0};
    def.balance->flight_ms=60000;def.balance->level_ms=400;
    def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
    def.press_wait=cp::PressWaitPolicy{250,300,250,false,true,650};
    skater_control::State native;input::PadOutput pad{};
    input::PadOutput out{};
    unsigned steered{},turning{},pressed_for{};
    Seen seen{};
    const unsigned up=press+bump.off,back=up+bump.air,up2=back+bump.down,back2=up2+bump.again;
    const auto publish=[&](unsigned at) {
        const bool flying=(bump.air && at>=up && at<back) || (bump.again && at>=up2 && at<back2);
        // The game starts the turn after two steps with the stick over, and it lasts 0.4 s.
        steered=!flying && !turning && (out.left_x || out.right_x)?steered+1:0;
        if(flying)turning=0;
        else if(turning)--turning;
        else if(steered>2 && !seen.turned) {turning=bump.hz*2/5;seen.turned=true;seen.at=at-press;}
        skater_control::Sample sample{true,flying?200u:turning?101u:100u,flying?2u:1u};
        pressed_for=!flying && !turning && out.right_y?pressed_for+1:0;
        sample.words[1]=flying?0u:pressed_for>2?(out.right_y<0?0x4000u:0x8000u):0xc000u;
        if(bump.falls && at>=up)sample.state=504;
        if(bump.rail && at>=back)sample.state=401;
        fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},bump.rail && at>=back,1.f/static_cast<float>(bump.hz));
        fixture::diagnostic_sample=sample;
        if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,1.f/static_cast<float>(bump.hz),false});
    };
    publish(100);
    check(cp::configure("knock",def,100).empty(),"config");
    bool reserved=false;
    for(unsigned at=101;at<end;++at) {
        if((at-100)%gap==0)publish(at);
        if(at%8)continue;
        pad.right_trigger=(at>=press && at<press+64) || (bump.second_rt && at>=up+48 && at<up+96)?255:0;
        const unsigned flick=press+bump.flick;
        pad.left_y=static_cast<std::int16_t>(!bump.flick?0:at>=flick && at<flick+48?29200:at>=flick+64 && at<flick+120?-29200:0);
        pad.buttons=bump.button && at>=up+32 && at<up+80?bump.button:std::uint16_t{0};
        fixture::diagnostic_active=true;fixture::diagnostic_clock=at;
        cp::tick(at,true);
        cp::observe(0,pad,at,true);
        if(!seen.admitted && at>=press && at<press+64)if(const auto edge=cp::press("knock",17,0,false,at)) {
            cp::SupportTurnRequest request{17,edge->sequence,at+140,skater_control::RevertSide::frontside};
            if(!bump.flat && !reserved) {
                request.reserve=true;
                reserved=cp::support_turn("knock",request,at).empty();
                request.reserve=false;
            }
            seen.admitted=cp::support_turn("knock",request,at).empty();
        }
        out=pad;cp::mask(0,out);
        if(!(seen.admitted && at>press+64) && !bump.flick)out.left_y=0;
        const auto status=cp::status("knock");
        if(status && (status->balance.pending || status->balance.holding))
            (void)cp::hold("knock",cp::Hold::balance,true,at,status->balance.input_sequence);
        if(status && status->balance.supported) {seen.balanced=true;break;}
    }
    fixture::diagnostic_active=false;
    cp::release("knock");
    return seen;
}
inline void run() {
    const auto expect=[](const Bump& bump,bool turned,bool balanced,const char* what) {
        const auto seen=play(bump);
        if(!seen.admitted || seen.turned!=turned || seen.balanced!=balanced)
            std::cerr<<bump.hz<<" Hz, off "<<bump.off<<" air "<<bump.air<<" down "<<bump.down<<" again "<<bump.again<<" flick "<<bump.flick
                <<": admitted "<<seen.admitted<<" turned "<<seen.turned<<" at "<<seen.at<<" balanced "<<seen.balanced<<'\n';
        check(seen.admitted && seen.turned==turned && seen.balanced==balanced,what);
    };
    for(const unsigned hz:{30u,60u}) {
        expect({hz},true,false,"a plain Revert turns");
        for(const unsigned off:{20u,46u,60u})for(const unsigned air:{70u,140u,300u,500u}) {
            if(hz==60 && off>46)continue; // It has begun by then.
            expect({hz,off,air},true,false,"a Revert knocked off the ground turns when the wheels are back");
            expect({hz,off,air,0,0,off+16},true,true,"and a Manual flicked in the hop follows it");
        }
        for(unsigned flick=70;flick<=230;flick+=8)
            expect({hz,46,139,0,0,flick},true,true,"whenever it is flicked, also as the wheels touch");
        // AC491, hop for hop.
        expect({hz,46,139,40,300},true,false,"two hops in a row");
        expect({hz,46,139,40,300,260},true,true,"two hops, and a Manual flicked in the second");
        expect({hz,46,700},false,false,"after a long flight nobody expects it");
        expect({hz,46,700,0,0,500},false,true,"and a Manual flicked in that flight is a Manual");
        for(const std::uint16_t button:{std::uint16_t{0x1000},std::uint16_t{0x2000},std::uint16_t{0x4000},std::uint16_t{0x8000}})
            expect({hz,46,250,0,0,0,button},false,false,"a trick pressed in the hop takes its place");
        expect({hz,46,250,0,0,0,0,true},false,false,"a new RT is for itself");
        expect({hz,46,250,0,0,0,0,false,true},false,false,"a turn on the flat ends at the edge, as before");
        expect({hz,46,250,0,0,0,0,false,false,true},false,false,"no Revert after a fall");
        expect({hz,46,250,0,0,0,0,false,false,false,true},false,false,"none on a rail");
    }
}
}
