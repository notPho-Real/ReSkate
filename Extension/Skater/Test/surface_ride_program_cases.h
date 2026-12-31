#pragma once
// Uses the fixture of control_program_tests.cpp, which includes it before main.
namespace surface_ride_program_cases {
using namespace dingosdk;
namespace program=control_program;
constexpr std::uint16_t button_y=0x8000,button_a=0x1000;
inline landing_pitch::Face wall() {
    // The fixture's rider is at 44, 55, 66: .9 out from this wall, riding along it.
    landing_pitch::Face face{{44,54,65.1f},{0,0,1},{1,2,3},{}};
    face.owner.value=8;face.gravity=9.81f;
    face.ride={true,.70f,.16f,1.40f,6.5f,12,50,1500,false};
    return face;
}
inline bool ride_writer(const program::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
    ++air_writer_calls;
    if(e.rail_trajectory || !e.request.face.ride.on || air_writer_fault)return false;
    applied=e.request.velocity;return true;
}
inline void pad(std::uint16_t buttons,std::uint64_t at) {program::observe(0,input::PadOutput{buttons},at,true);}
struct Setup {
    program::AirMotionRequest request{};
    bool ready{};
};
inline Setup prepare_with(unsigned control,bool ground) {
    program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
    fixture::observed.flip_id=-1;fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    fixture::motion_available=true;fixture::motion_missing=fixture::motion_state_mismatch=fixture::motion_owner_changed=false;
    fixture::motion_state_override=0;fixture::root_missing=fixture::root_nonfinite=fixture::publication_available=false;
    fixture::motion_position={44,55,66};fixture::motion_velocity={6,2,-1};fixture::delivery={};
    grind_target::test_target.reset();air_writer_calls=air_writer_fault=0;
    auto def=definition();
    def.control_order={13,14,15,12,8,16,6,9,17,7};def.capture_buttons=0xf38f;def.capture_axes=12;
    auto& rail_rule=def.rules.front();rail_rule.action=program::Action::rail_align;
    rail_rule.pattern.steps[0].code=15;rail_rule.cancel_controls=0x37030;
    def.rail_entry=program::RailEntryPolicy{15,0x37030};def.capture_triggers=3;def.observe_motion=true;
    check(program::configure("ride",def,100).empty(),"ride fixture configures");
    if(ground){auto& f=fixture::observed;f.airborne=false;f.state=100;f.mode=1;f.contacts=0xc000;fixture::motion_velocity={6,0,-1};}
    pad(0,100);fixture::step(110);
    pad(static_cast<std::uint16_t>(1u<<control),120);
    Setup result;
    const auto edge=program::press("ride",control,0,false,120);
    const auto owner=program::binding("ride",120);
    if(!edge || !owner){check(false,"ride press is seen");return result;}
    check(ground || (!edge->claimed && program::rail_entry(fixture::rider,120).decision==program::RailEntryDecision::allow),
        "Y searches for a rail before anybody picks a wall");
    result.request={*owner,control,edge->sequence,fixture::observed.physics_step,200,{6,4,0},9.81f,{.05f,.00001f,4,.25f},0x7030};
    result.request.face=wall();result.ready=true;
    return result;
}
inline Setup prepare(unsigned control=15) {return prepare_with(control,false);}
inline bool submitted(std::uint64_t sequence) {
    const auto receipt=program::air_motion_receipt("ride");
    return receipt && receipt->state==program::AirMotionReceipt::State::submitted && receipt->sequence==sequence;
}
struct Writer {std::uint64_t calls{};bool leave{},finish{};};
inline bool drive(std::uint64_t now,Writer& seen) {
    program::PitchTrace trace{};
    struct Both {Writer* seen;program::PitchTrace* trace;} both{&seen,&trace};
    const auto write=[](const skater_control::Frame&,const landing_pitch::Face& f,void* user) noexcept {
        auto& b=*static_cast<Both*>(user);
        ++b.seen->calls;b.seen->leave=f.ride.leave;
        if(b.seen->finish){b.trace->finished=true;return false;}
        return f.ride.on;
    };
    return program::execute_landing_pitch(5,4,now,program::PitchPass::prepare,write,&both,&trace) &&
        program::execute_landing_pitch(5,4,now,program::PitchPass::drive,write,&both,&trace);
}
inline void starts() {
    for(unsigned fault=0;fault<13;++fault) {
        auto s=prepare();if(!s.ready)return;
        auto& r=s.request;
        if(fault==1)r.face.owner={};
        if(fault==2)r.face.point[2]=62;      // Too far from the wall.
        if(fault==3)r.face.point[2]=66.5f;   // Behind it.
        if(fault==4)r.face.ride.gap=.02f;
        if(fault==5)r.face.guide.on=true;
        if(fault==6)r.face.normal={0,1,0};
        if(fault==7)fixture::observed.flip_id=1; // The launch's own pop still plays.
        if(fault==8)fixture::observed.contacts=0xc000;
        if(fault==9)pad(0xc000,121);         // X is down as well.
        if(fault==10)++r.sequence;
        if(fault==11)fixture::observed.rail_family=true;
        if(fault==12)r.valid_until=120+transfer_guide::blocked_press_ms+1;
        const auto why=program::queue_air_motion("ride",r,121);
        check(why.empty()==(fault==0),"a ride starts only beside a checked wall, in free flight, with its own button");
        if(why.empty()!=(fault==0))std::cerr<<"ride start "<<fault<<": "<<why<<"\n";
        if(fault)continue;
        program::execute_air_motion(3,125,ride_writer);
        const auto taken=program::press("ride",15,r.sequence,false,125);
        check(taken && taken->claimed,"the ride takes the press");
        check(submitted(r.sequence) && air_writer_calls==1 && program::landing_pitch_armed(5),"and is written once");
        check(program::rail_entry(fixture::rider,126).decision==program::RailEntryDecision::allow,"Y held on through a ride still takes a rail it comes to");
    }
}
// The caller may want the start alone, and leave the board to the game.
inline void free_start() {
    auto s=prepare();if(!s.ready)return;
    s.request.face.ride.free=true;
    check(program::queue_air_motion("ride",s.request,121).empty(),"a free ride queues");
    program::execute_air_motion(3,125,ride_writer);
    check(submitted(s.request.sequence) && air_writer_calls==1,"its start is written");
    check(!program::landing_pitch_armed(5),"and nothing steers the board afterwards");
    Writer seen{};fixture::step(142);pad(button_y,142);
    check(!drive(143,seen) && !seen.calls,"not on any later step");
}
// A short tap ends the rail search before the caller has measured its wall.
inline void tapped_start() {
    auto s=prepare();if(!s.ready)return;
    pad(0,135);
    check(program::queue_air_motion("ride",s.request,140).empty(),"a tap of Y is enough");
    program::execute_air_motion(3,145,ride_writer);
    check(submitted(s.request.sequence),"and is written");
    auto again=s.request;++again.step;
    check(!program::queue_air_motion("ride",again,150).empty(),"a press rides once");
}
inline void refused_start_keeps_rail() {
    auto s=prepare();if(!s.ready)return;
    s.request.face.point[2]=62;
    check(!program::queue_air_motion("ride",s.request,121).empty(),"no wall, no ride");
    check(program::rail_entry(fixture::rider,122).decision==program::RailEntryDecision::allow,"and Y still finds its rail");
}
inline void rides() {
    for(unsigned fault=0;fault<8;++fault) {
        auto s=prepare();if(!s.ready)return;
        if(!program::queue_air_motion("ride",s.request,121).empty()){check(false,"ride queues");return;}
        program::execute_air_motion(3,125,ride_writer);
        Writer seen{};
        fixture::step(142);pad(button_y,142);
        check(drive(143,seen) && !drive(144,seen) && seen.calls==2,"one target for each step");
        fixture::step(158);pad(fault==1?std::uint16_t{0}:button_y,158);
        if(fault==2)fixture::observed.contacts=0x4000;
        if(fault==3)++fixture::observed.airborne_episode;
        if(fault==4)fixture::observed.rail_family=true;
        if(fault==5)seen.finish=true;
        if(fault==6)fixture::observed.flip_id=2;
        if(fault==7)program::release("ride");
        const bool on=fault<=1 || fault==6;
        check(drive(160,seen)==on,"letting go of Y or a flip keeps the ride's guide, a landing ends it");
        check(program::landing_pitch_armed(5)==on,"an ended ride is over for good");
    }
}
// A pressed during the ride: until its write the ride goes on, afterwards the jump steers.
inline void jumps() {
    for(unsigned fault=0;fault<3;++fault) {
        auto s=prepare();if(!s.ready)return;
        if(!program::queue_air_motion("ride",s.request,121).empty()){check(false,"ride queues");return;}
        program::execute_air_motion(3,125,ride_writer);
        Writer seen{};
        fixture::step(142);pad(button_y,142);check(drive(143,seen),"the ride drives");
        fixture::step(158);pad(button_y|button_a,158);
        const auto edge=program::press("ride",12,0,false,158);
        const auto mine=edge?program::press("ride",12,edge->sequence,true,158):std::nullopt;
        check(mine && mine->claimed,"A in a ride can be claimed");if(!mine)continue;
        auto jump=s.request;jump.control=12;jump.sequence=edge->sequence;jump.step=fixture::observed.physics_step;
        jump.valid_until=230;jump.velocity={6,4.5f,2.5f};jump.face.ride.leave=true;jump.cancel_controls=0x6030;
        if(fault==2)jump.cancel_controls=0xf030;
        const auto why=program::queue_air_motion("ride",jump,159);
        check(why.empty()==(fault!=2),"a held Y stops the jump only when the caller says so");
        check(drive(160,seen) && !seen.leave,"the ride goes on while the jump waits");
        if(fault==2)continue;
        if(fault==1)air_writer_fault=1;
        fixture::step(175);pad(button_y|button_a,175);
        program::execute_air_motion(3,176,ride_writer);
        check(submitted(jump.sequence)==(fault==0),"the jump is written");
        check(drive(177,seen) && seen.leave==(fault==0),"a refused jump leaves the ride as it was");
    }
}
inline void restore() {grind_target::test_target.reset();program::cancel_all();
    fixture::motion_position={11,22,33};fixture::motion_velocity={4,5,6};fixture::reset_frame();}
inline void run() {starts();tapped_start();free_start();refused_start_keeps_rail();rides();jumps();restore();}
}
