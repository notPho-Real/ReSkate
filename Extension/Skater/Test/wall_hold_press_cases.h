#pragma once
// Uses the fixture of control_program_tests.cpp, which includes it before main.
// A trick pressed while a contact motion holds the rider at a wall. AC358 and AC359
// pressed X 0.32 s after A, in the hold: it was cancelled and the rider fell, 3 of 3.
namespace wall_hold_press_cases {
using namespace dingosdk;
namespace program=control_program;
using Receipt=prepared_contact_motion::Receipt;
constexpr std::uint32_t tricks=0x3e330;
constexpr std::uint16_t jump=0x1000,grab=0x2000,flip=0x4000;
inline void catalog() {
    const auto* identity=program::flip_identity(program::Action::kickflip);
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    fixture::catalog->prepared.emplace_back(identity->ordinary,false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,-20000,-24000},{18,23000,24000},{21,0,0},{55,0,0}});
    fixture::catalog->prepared.back().held_air_steps={{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}};
    for(const std::uint8_t id:{std::uint8_t{1},std::uint8_t{16}})
        fixture::catalog->prepared.emplace_back(id,id==16,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,-20000},{18,0,24000},{21,0,0},{55,0,0}});
}
// As the plugin asks for it: a press waits for its flight, and none counts under the jump button.
inline program::Definition layout(bool with_grab) {
    auto def=definition();
    def.control_order={12,13,14,15,8,16,6,9,17,7};
    def.capture_buttons=0xf38f;def.capture_triggers=3;def.observe_motion=true;
    def.press_wait=program::PressWaitPolicy{};
    def.press_wait->jump_ms=250;def.press_wait->air_ms=300;def.press_wait->before_takeoff_ms=250;
    def.rules[0].repeat_limit=2;def.rules[0].repeat_ms=300;def.rules[0].cancel_controls=0x3b030;
    program::Rule launch;
    launch.action=program::Action::select_held;launch.decision_controls=0x10000;
    launch.pattern.steps[0]={input::ControlSource::buttons,12,input::ControlEdge::press};
    launch.pattern.count=1;launch.pattern.window_ms=150;launch.pattern.priority=1;launch.pattern.required_tags=2;
    def.rules.push_back(launch);
    if(!with_grab)return def;
    program::Rule rule;
    rule.action=program::Action::grab;rule.grab="basic_bs_grab";rule.cancel_controls=0x39030;
    rule.pattern.steps[0]={input::ControlSource::buttons,13,input::ControlEdge::press};
    rule.pattern.count=1;rule.pattern.window_ms=300;rule.pattern.priority=3;rule.pattern.required_tags=1;
    def.rules.push_back(rule);
    return def;
}
struct Wall {
    program::Binding binding{};
    std::uint64_t sequence{};
    bool ready{};
    bool authority(std::uint64_t at) const {
        return program::motion_authority(binding,tricks,at).has_value();
    }
    void observe(std::uint64_t at,std::uint16_t buttons,std::uint8_t right=0,std::uint8_t left=0) const {
        fixture::step(at);
        input::PadOutput pad{buttons};pad.right_trigger=right;pad.left_trigger=left;
        program::observe(0,pad,at,true);
    }
};
// A pressed at 120, on the wall from 130. Let go of A there unless it stays down.
inline Wall plant(bool jump_down=false,bool with_grab=false) {
    Wall wall;
    program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
    fixture::observed.flip_id=-1;fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    fixture::motion_available=true;fixture::motion_missing=fixture::motion_state_mismatch=fixture::motion_owner_changed=false;
    fixture::motion_state_override=0;fixture::root_missing=fixture::root_nonfinite=fixture::publication_available=false;
    fixture::delivery={};motion_receipt_fixture::value={};
    const auto why=program::configure("hold",layout(with_grab),100);
    if(!why.empty())std::cerr<<"wall hold layout: "<<why<<"\n";
    check(why.empty(),"wall hold fixture configures");
    program::observe(0,input::PadOutput{},100,true);fixture::step(110);
    program::observe(0,input::PadOutput{jump},120,true);
    const auto seen=program::press("hold",12,0,false,120);
    const auto owner=program::binding("hold",120);
    if(!seen || !owner){check(false,"wall press is seen");return wall;}
    wall.binding=*owner;wall.sequence=seen->sequence;
    check(program::press("hold",12,seen->sequence,true,120)->claimed,"wall press is claimed");
    const program::PreparedMotionRequest request{*owner,12,seen->sequence,fixture::observed.physics_step,570,tricks};
    check(program::queue_prepared_motion("hold",request,prepared_parameters(),120).empty(),"the plant is asked for");
    program::execute_prepared_motion(3,5,77,130,
        +[](const program::PreparedMotionExecution&,std::uintptr_t,std::uintptr_t,void*) noexcept {
            return program::PreparedMotionResult::submitted;
        },nullptr);
    motion_receipt_fixture::binding=*owner;
    motion_receipt_fixture::value={Receipt::State::holding,seen->sequence,9,130,0,fixture::observed};
    wall.observe(150,jump_down?jump:std::uint16_t{0});
    wall.ready=wall.authority(150);
    check(wall.ready,"the wall holds the rider while nothing else is pressed");
    return wall;
}
inline void let_go(std::uint64_t at) {
    motion_receipt_fixture::value.state=Receipt::State::released;motion_receipt_fixture::value.finished_at=at;
}
inline std::uint32_t requests() {const auto s=program::status("hold");return s?static_cast<std::uint32_t>(s->requests):99u;}
// Every button or trigger a trick starts with, pressed at any time of the hold.
inline void holds() {
    for(unsigned control=4;control<18;++control) {
        if(!(tricks&(1u<<control)))continue;
        for(const std::uint64_t pressed:{160u,220u,290u}) {
            const auto wall=plant();
            if(!wall.ready)continue;
            bool kept=true;
            for(std::uint64_t at=160;at<300;at+=10) {
                const bool down=at>=pressed;
                wall.observe(at,down && control<16?static_cast<std::uint16_t>(1u<<control):std::uint16_t{0},
                    down && control==17?std::uint8_t{255}:std::uint8_t{0},
                    down && control==16?std::uint8_t{255}:std::uint8_t{0});
                kept=kept && wall.authority(at);
            }
            if(!kept)std::cerr<<"wall hold dropped by control "<<control<<" at "<<pressed<<"\n";
            check(kept,"a control pressed on the wall does not drop the rider");
            check(!requests(),"and starts nothing while the wall holds them");
        }
    }
}
// Down then up is a Manual, and with a button behind it a special. Neither drops the rider.
inline void throws() {
    const auto wall=plant();
    bool kept=true;
    const std::array<std::uint16_t,6> pads{0,2,0,1,0,flip};
    for(unsigned i=0;i<pads.size();++i) {
        const auto at=170+20*i;
        wall.observe(at,pads[i]);kept=kept && wall.authority(at);
    }
    check(kept,"directions and a button on the wall keep the hold");
}
// The press comes out once, with its own time, as they leave the wall.
inline void flips() {
    catalog();
    for(const std::uint64_t pressed:{140u,200u,290u})for(const std::uint64_t end:{300u,520u})for(const bool tap:{false,true}) {
        const auto wall=plant();
        if(!wall.ready)continue;
        for(std::uint64_t at=160;at<end;at+=10) {
            const bool down=at>=pressed && (!tap || at<pressed+60);
            wall.observe(at,down?flip:std::uint16_t{0});
            check(wall.authority(at) && !requests(),"the flip waits for the end of the hold");
        }
        let_go(end);
        for(std::uint64_t at=end+10;at<end+120;at+=10) {
            wall.observe(at,tap?std::uint16_t{0}:flip);
            check(wall.authority(at),"the finished plant can still be read while the flip begins");
        }
        const auto status=program::status("hold");
        if(requests()!=1)std::cerr<<"wall flip at "<<pressed<<" end "<<end<<" tap "<<tap<<": "<<requests()<<"\n";
        check(status && status->requests==1 && status->gesture.pressed_at>=pressed &&
            status->gesture.pressed_at<pressed+30,"the flip comes once as they leave the wall");
    }
}
inline void grabs() {
    const auto wall=plant(false,true);
    for(std::uint64_t at=160;at<300;at+=10) {
        wall.observe(at,at>=200?grab:std::uint16_t{0});
        check(wall.authority(at) && !requests(),"a grab waits for the end of the hold");
    }
    let_go(300);
    for(std::uint64_t at=310;at<400;at+=10)wall.observe(at,grab);
    check(requests()==1,"the grab comes once as they leave the wall");
}
// Unchanged: a trick under the jump button is no trick, one held before the wall
// still drops the plant, and a hold that failed gives the press back at once.
inline void unchanged() {
    for(const auto button:{flip,grab}) {
        const auto wall=plant(true,true);
        for(std::uint64_t at=160;at<300;at+=10) {
            wall.observe(at,at>=200?static_cast<std::uint16_t>(jump|button):jump);
            check(wall.authority(at),"the jump button and a trick keep the hold");
        }
        let_go(300);
        for(std::uint64_t at=310;at<700;at+=10)wall.observe(at,at<350?static_cast<std::uint16_t>(jump|button):button);
        check(!requests(),"a trick pressed under the jump button stays ignored");
    }
    {
        const auto wall=plant();
        for(std::uint64_t at=160;at<220;at+=10)wall.observe(at,at>=200?flip:std::uint16_t{0});
        motion_receipt_fixture::value.state=Receipt::State::cancelled;motion_receipt_fixture::value.finished_at=220;
        check(!wall.authority(220),"a cancelled hold has no claim over the buttons");
    }
    {
        const auto wall=plant();
        let_go(160);
        for(std::uint64_t at=170;at<600;at+=10)wall.observe(at,at>=500?flip:std::uint16_t{0});
        check(!wall.authority(590),"long after the wall another trick ends its authority as before");
    }
}
inline void run() {
    const auto saved=fixture::catalog;
    catalog();
    holds();throws();flips();grabs();unchanged();
    program::cancel_all();fixture::catalog=saved;fixture::gesture_permitted=true;
    motion_receipt_fixture::value={};motion_receipt_fixture::binding={};
}
}
