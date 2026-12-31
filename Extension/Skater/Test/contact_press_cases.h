#pragma once
// Uses the fixture of control_program_tests.cpp, which includes it before main.
// A press may come well before the wall it is meant for.
namespace contact_press_cases {
using namespace dingosdk;
namespace program=control_program;
using State=program::AirMotionReceipt::State;
constexpr std::uint16_t button_a=0x1000,button_x=0x4000;
struct Wall {std::uint64_t from{};unsigned asked{};std::uint64_t pressed{};};
inline program::PreparedMotionResult wall_writer(const program::PreparedMotionExecution& e,
        std::uintptr_t,std::uintptr_t,void* user) noexcept {
    auto& wall=*static_cast<Wall*>(user);
    ++wall.asked;wall.pressed=e.pressed_at;
    return e.frame.sampled_at>=wall.from?program::PreparedMotionResult::submitted:program::PreparedMotionResult::waiting;
}
inline bool ask(std::uint64_t until) {
    program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
    fixture::observed.flip_id=-1;fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    fixture::motion_available=true;fixture::motion_missing=fixture::motion_state_mismatch=fixture::motion_owner_changed=false;
    fixture::motion_state_override=0;fixture::root_missing=fixture::root_nonfinite=fixture::publication_available=false;
    fixture::motion_position={44,55,66};fixture::motion_velocity={6,2,-1};fixture::delivery={};
    auto def=definition();def.control_order={12,13,14,15,8,16,6,9,17,7};
    def.capture_buttons=0xf38f;def.capture_triggers=3;def.observe_motion=true;
    check(program::configure("wall",def,100).empty(),"wall press fixture configures");
    program::observe(0,input::PadOutput{},100,true);fixture::step(110);
    program::observe(0,input::PadOutput{button_a},120,true);
    const auto seen=program::press("wall",12,0,false,120);
    const auto owner=program::binding("wall",120);
    if(!seen || !owner){check(false,"wall press is seen");return false;}
    const auto taken=program::press("wall",12,seen->sequence,true,120);
    check(taken && taken->claimed,"wall press is claimed");
    const program::PreparedMotionRequest request{*owner,12,seen->sequence,fixture::observed.physics_step,until,0x3e330};
    const auto why=program::queue_prepared_motion("wall",request,prepared_parameters(),120);
    if(why.empty()!=(until<=570))std::cerr<<"wall press: "<<why<<"\n";
    check(why.empty()==(until<=570),"a press waits for its wall up to 450 ms");
    return why.empty();
}
inline State state() {const auto r=program::air_motion_receipt("wall");return r?r->state:State::none;}
// Late walls, and changes on the way that leave the flight as it was.
inline void arrives() {
    for(const unsigned hz:{30u,60u,120u})for(const std::uint64_t from:{130u,260u,400u,540u,600u})for(unsigned change=0;change<3;++change) {
        if(!ask(570))continue;
        Wall wall{from};
        for(std::uint64_t at=130;at<700 && state()==State::pending;at+=1000/hz) {
            fixture::step(at);
            if(at>=230 && change==1)fixture::observed.action_generation=40;
            if(at>=230 && change==2){fixture::observed.mode=1;fixture::observed.mode_generation=41;}
            program::observe(0,input::PadOutput{at<250?button_a:std::uint16_t{0}},at,true);
            program::execute_prepared_motion(3,5,77,at,wall_writer,&wall);
        }
        const bool reached=from<600;
        if((state()==State::submitted)!=reached) {
            const auto r=program::air_motion_receipt("wall");
            std::cerr<<"wall press hz "<<hz<<" from "<<from<<" change "<<change<<": "<<(r && r->reason?r->reason:"?")<<"\n";
        }
        check((state()==State::submitted)==reached,"the wall is met while its press still counts, and never later");
        check(wall.pressed==120,"a wait never renews the press");
    }
    (void)ask(571);
}
// Whatever ends the wait does so at once: nothing the player does next is held up.
inline void yields() {
    for(unsigned fault=0;fault<5;++fault) { // Only the last one keeps its wait.
        if(!ask(570))continue;
        Wall wall{400};
        fixture::step(200);
        if(fault==1){auto& f=fixture::observed;f.airborne=false;f.state=100;f.mode=1;f.contacts=0xc000;++f.air_departure;}
        if(fault==2)++fixture::observed.airborne_episode;
        if(fault==3)fixture::observed.flip_id=2; // The game's own trick.
        program::observe(0,input::PadOutput{fault==0?button_x:std::uint16_t{0}},200,true);
        if(fault<3)check(state()==State::refused,"another control or the end of the flight drops the wait in the same poll");
        if(fault==4)check(state()==State::pending,"letting go of the button does not");
        fixture::step(405);program::observe(0,input::PadOutput{},405,true);fixture::step(410);
        program::execute_prepared_motion(3,5,77,410,wall_writer,&wall);
        if((state()==State::submitted)!=(fault==4)) {
            const auto r=program::air_motion_receipt("wall");
            std::cerr<<"dropped press "<<fault<<": "<<(r && r->reason?r->reason:"?")<<"\n";
        }
        check((state()==State::submitted)==(fault==4),"a dropped press cannot plant later");
    }
}
// The game can report flip 0 for a single step while nothing is selected (AC327: the step
// after the press). That is no trick, so the press keeps its wait, and its deadline.
inline void flickers() {
    for(unsigned fault=0;fault<4;++fault) {
        if(!ask(570))continue;
        Wall wall{220};
        for(std::uint64_t at=130;at<640 && state()==State::pending;at+=33) {
            fixture::step(at);
            fixture::observed.flip_id=fault==1?0:at<140?(fault==2?2:0):-1;
            if(fault==3 && at<140)++fixture::observed.airborne_episode;
            program::observe(0,input::PadOutput{at<200?button_a:std::uint16_t{0}},at,true);
            program::execute_prepared_motion(3,5,77,at,wall_writer,&wall);
            if(at<140)check(!wall.asked,"nothing is planted while the selection is unsettled");
        }
        check((state()==State::submitted)==(fault==0),"one unsettled step costs no plant; a trick, another flight or no end to it does");
        check(state()!=State::pending,"and the press still ends in time");
    }
}
struct Approach {body_motion::Sample seen{};std::uint64_t at{};};
inline program::PreparedMotionResult approach_writer(const program::PreparedMotionExecution& e,
        std::uintptr_t,std::uintptr_t,void* user) noexcept {
    auto& result=*static_cast<Approach*>(user);result.seen=e.approach;result.at=e.frame.sampled_at;
    return program::PreparedMotionResult::waiting;
}
// The wall takes the speed in one step. The approach before it stays known for
// 200 ms, from this flight's own records only.
inline void remembers() {
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<2;++fault) {
        if(!ask(570))continue;
        Approach out;unsigned known=0;
        for(std::uint64_t at=130;at<520;at+=1000/hz) {
            const bool touched=at>=200;
            fixture::motion_velocity=touched?std::array<float,3>{.2f,1,-1}:std::array<float,3>{6,2,-1};
            if(fault==1 && touched)fixture::observed.airborne_episode=9;
            fixture::step(at);program::observe(0,input::PadOutput{button_a},at,true);out={};
            program::execute_prepared_motion(3,5,77,at,approach_writer,&out);
            if(fault==1 && touched){check(!out.at,"another flight ends the wait");continue;}
            check(out.at==at,"the wait goes on");
            if(!touched)check(out.seen.velocity[0]==6,"the approach is the current motion");
            else if(at<=390){check(out.seen.step && out.seen.velocity[0]==6,"a touch keeps the approach before it");++known;}
            else if(at>410)check(out.seen.velocity[0]!=6,"an old approach is forgotten");
        }
        check((known>1)==(fault==0),"the approach outlives the touch");
    }
}
// AC334 pack4: the board met the wall, A came 80 ms later, and the first step that could
// plant was 132 ms after the last one still moving at the wall. Its approach was forgotten
// by then, and the rider fell. Times as recorded, from the last moving step at 1000.
inline void late_press() {
    if(!ask(570))return;
    program::cancel_all();fixture::reset_frame();fixture::observed.flip_id=-1;
    auto def=definition();def.control_order={12,13,14,15,8,16,6,9,17,7};
    def.capture_buttons=0xf38f;def.capture_triggers=3;def.observe_motion=true;
    check(program::configure("wall",def,900).empty(),"late press fixture configures");
    const auto step=[](std::uint64_t at,std::uint16_t buttons,const std::array<float,3>& v) {
        fixture::motion_velocity=v;fixture::step(at);program::observe(0,input::PadOutput{buttons},at,true);
    };
    step(964,0,{.3f,1.4f,4});step(1000,0,{.2f,0,3.8f});
    step(1029,0,{.2f,-.4f,.1f});step(1063,0,{.1f,-1.2f,.1f});
    program::observe(0,input::PadOutput{button_a},1094,true);
    const auto seen=program::press("wall",12,0,false,1094);const auto owner=program::binding("wall",1094);
    if(!seen || !owner){check(false,"late press is seen");return;}
    check(program::press("wall",12,seen->sequence,true,1094).has_value(),"late press is claimed");
    step(1098,button_a,{-2.9f,-1.5f,.3f});
    const program::PreparedMotionRequest request{*owner,12,seen->sequence,fixture::observed.physics_step,1500,0x3e330};
    check(program::queue_prepared_motion("wall",request,prepared_parameters(),1100).empty(),"late press waits for its wall");
    step(1132,button_a,{-1.8f,1.7f,.7f});Approach out;
    program::execute_prepared_motion(3,5,77,1132,approach_writer,&out);
    check(out.at==1132 && out.seen.velocity[2]>=3.8f,"the approach is still known when a late press gets its step");
}
inline void run() {arrives();flickers();yields();remembers();late_press();}
}
