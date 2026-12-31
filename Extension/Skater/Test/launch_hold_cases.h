#pragma once
// An Ollie keeps its launch open for a flip while the board rises. Included by
// control_program_tests.cpp, whose fixture it uses.
namespace launch_hold_cases {
namespace program=dingosdk::control_program;
namespace input=dingosdk::input;
enum class Case {ollie,nollie,not_asked_for,no_flip,lands,transfer,time_ends,flips};
inline void publish(dingosdk::skater_control::State& native,std::uint64_t at,unsigned state,int id) {
    dingosdk::skater_control::Sample sample;sample.valid=true;sample.state=state;
    sample.crouch_mode=state==201?2u:state==100 && id==-1?1u:0u; // The jump crouches before it leaves.
    sample.words[1]=state==100?0xc000:0;
    fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,id,6},false,1.0f/60.0f);
    if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.0f/60.0f,false});
}
inline void poll(unsigned buttons,std::uint64_t at,bool rt=false) {
    input::PadOutput pad{};pad.buttons=static_cast<std::uint16_t>(buttons);pad.right_trigger=rt?255:0;
    program::observe(0,pad,at,true);program::mask(0,pad);
}
inline void configure(Case which) {
    auto def=definition();
    def.control_order={12,14,17};def.capture_buttons=0x5000;def.capture_triggers=3;def.observe_motion=true;
    auto flip=def.rules[0];flip.pattern.window_ms=300;
    auto& jump=def.rules[0];jump.action=which==Case::nollie?program::Action::nollie:program::Action::ollie;
    jump.pattern.required_tags=2;jump.pattern.steps[0].code=12;
    if(which!=Case::no_flip)def.rules.push_back(flip);
    def.press_wait=program::PressWaitPolicy{250,300,250,false,false,which==Case::not_asked_for?0u:650u};
    const auto refused=program::configure("flight",def,100);
    if(!refused.empty())std::cerr<<refused<<'\n';
    check(refused.empty(),"a launch hold configures");
}
// A Spine Transfer or Acid Drop starts where the launch has ended.
inline void transfer() {
    poll(0,295,true);
    const auto edge=program::press("flight",17,0,false,295);
    check(edge && program::press("flight",17,edge->sequence,true,295)->claimed,"the transfer after an Ollie owns its press");
    program::AirMotionRequest request{*program::binding("flight",295),17,edge->sequence,fixture::observed.physics_step,345,{5,3,6},9,
        {.05f,.00001f,1.5f,.25f},0xf030};
    request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
    request.face.owner.value=8;request.face.lip=request.face.guide.on=request.redirect_clear=true;
    const auto why=program::queue_air_motion("flight",request,296);
    if(!why.empty())std::cerr<<why<<'\n';
    check(why.empty(),"a held launch does not refuse a transfer");
    program::execute_air_motion(3,297,[](const program::AirMotionExecution& e,std::array<float,3>& applied)noexcept {
        applied=e.request.velocity;return true;
    });
}
inline void one(Case which) {
    const int pop=which==Case::nollie?16:1;
    dingosdk::skater_control::State native;
    publish(native,100,100,-1);configure(which);
    poll(0,100);poll(0x1000,101);publish(native,117,100,-1);poll(0x1000,117);
    for(std::uint64_t at=134;at<220;at+=17) {publish(native,at,100,pop);poll(0x1000,at);}
    fixture::launch_until=0;
    poll(0,220);publish(native,236,103,pop);poll(0,236);
    check(!fixture::launch_until,"a launch still on the ground is not held");
    publish(native,253,200,pop);poll(0,253);publish(native,270,201,pop);poll(0,270);
    const std::uint64_t until=which==Case::not_asked_for || which==Case::no_flip?0:870;

    check(fixture::launch_until==until,"an Ollie or Nollie with a flip to wait for keeps its launch open");
    publish(native,287,201,-1);poll(0,287);
    check(fixture::launch_until==until,"also once the game has let go of the jump's selection");
    check(!until || fixture::launch_slowest==-1.5f,"a little past the top of the Ollie");
    if(which==Case::lands) {
        publish(native,304,100,-1);poll(0,304);
        check(!fixture::launch_until,"landing ends it");
    } else if(which==Case::transfer) {
        transfer();publish(native,304,201,-1);poll(0,304);
        check(!fixture::launch_until,"the transfer ends it");
    } else if(which==Case::time_ends) {
        std::uint64_t at=304;
        for(;at<870;at+=17) {
            publish(native,at,201,-1);poll(0,at);
            check(fixture::launch_until==870,"polling never extends it");
        }
        publish(native,at,201,-1);poll(0,at);
        check(!fixture::launch_until,"its time ends it");
    } else if(which==Case::flips) {
        const auto before=fixture::requests;
        fixture::actor_trick=1;poll(0x4000,295);
        check(fixture::requests==before+1 && fixture::launch_until==870,"the launch it holds takes the flip");
    }
}
inline void run() {
    const auto catalog=fixture::catalog;
    fixture::catalog=std::make_shared<dingosdk::skater_actions::NativeGestureCatalog>();
    for(const std::uint8_t id:{std::uint8_t{1},std::uint8_t{16}})
        fixture::catalog->prepared.emplace_back(id,id==16,dingosdk::skater_actions::NativeGestureContext::ground,
            std::vector<dingosdk::skater_actions::StickStep>{{0,0,-32767},{1,0,32767},{2,0,0},{3,0,0}});
    for(const auto which:{Case::ollie,Case::nollie,Case::not_asked_for,Case::no_flip,Case::lands,Case::transfer,Case::time_ends,Case::flips}) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();fixture::delivery={};
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=fixture::request_allowed=true;
        fixture::motion_available=true;fixture::motion_missing=fixture::motion_state_mismatch=false;
        one(which);
    }
    program::cancel_all();fixture::catalog=catalog;fixture::actor_trick.reset();fixture::delivery={};fixture::reset_frame();
}
}
